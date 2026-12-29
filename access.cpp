#include "access.h"
#include <QPasswordDigestor>
#include <QRandomGenerator>
#include <QtSql>
#include <optional>
#ifdef Q_OS_WIN
#include <qt_windows.h>
// The CNG header requires Windows type declarations.
#include <bcrypt.h>
#endif

namespace Access
{
namespace
{
const QString connection = "local-accounts";
constexpr int rounds = 600000;
constexpr int registeredId = 0x444D5301;
constexpr int pendingId = 0x444D5302;

int setupState()
{
    QSqlQuery marker;
    if (!marker.exec("PRAGMA application_id") || !marker.next())
        throw QString("Cannot verify account setup.");
    return marker.value(0).toInt();
}

void setSetupState(int state)
{
    QSqlQuery marker;
    if (!marker.exec(QString("PRAGMA application_id=%1").arg(state)))
        throw marker.lastError().text();
    if (setupState()!=state) throw QString("Account setup could not be verified.");
}

struct Session
{
    Account account;
    qint64 version;
    bool demo;
};
std::optional<Session> session;

QSqlQuery query(const QString &sql, QVariantList args = {})
{
    if (!QSqlDatabase::contains(connection))
        throw QString("Account storage is unavailable.");
    QSqlQuery q(QSqlDatabase::database(connection));
    if (!q.prepare(sql))
        throw q.lastError().text();
    for (const auto &value : args)
        q.addBindValue(value);
    if (!q.exec())
    {
        if (q.lastError().text().contains("UNIQUE constraint failed"))
            throw QString("This username is already in use.");
        throw q.lastError().text();
    }
    return q;
}

QByteArray derive(const QString &password, const QByteArray &salt)
{
#ifdef Q_OS_WIN
    // CNG and Qt use the same UTF-8 bytes and PBKDF2-HMAC-SHA256 parameters.
    QByteArray hash(32, 0);
    auto bytes = password.toUtf8();
    auto inputSalt = salt;
    BCRYPT_ALG_HANDLE handle = nullptr;
    if (!BCRYPT_SUCCESS(
            BCryptOpenAlgorithmProvider(&handle, BCRYPT_SHA256_ALGORITHM, nullptr, BCRYPT_ALG_HANDLE_HMAC_FLAG)))
        throw QString("Password processing is unavailable.");
    auto status = BCryptDeriveKeyPBKDF2(handle, reinterpret_cast<PUCHAR>(bytes.data()), ULONG(bytes.size()),
                                        reinterpret_cast<PUCHAR>(inputSalt.data()), ULONG(inputSalt.size()), rounds,
                                        reinterpret_cast<PUCHAR>(hash.data()), ULONG(hash.size()), 0);
    BCryptCloseAlgorithmProvider(handle, 0);
    if (!BCRYPT_SUCCESS(status))
        throw QString("Cannot process the password.");
#else
    auto hash = QPasswordDigestor::deriveKeyPbkdf2(QCryptographicHash::Sha256, password.toUtf8(), salt, rounds, 32);
    if (hash.size() != 32)
        throw QString("Cannot process the password.");
#endif
    return hash;
}
QByteArray saltFor(const QString &password)
{
    if (password.trimmed().isEmpty() || password.size() < 15 || password.size() > 256)
        throw QString("Use a password of 15 to 256 characters.");
    quint32 words[4];
    QRandomGenerator::system()->fillRange(words);
    return QByteArray(reinterpret_cast<const char *>(words), sizeof(words));
}
void insert(QString name, Role role, const QString &password, bool first)
{
    name = name.trimmed();
    if (!QRegularExpression("^[A-Za-z0-9._-]{3,48}$").match(name).hasMatch())
        throw QString("Use 3 to 48 letters, digits, dots, underscores or hyphens.");
    auto salt = saltFor(password);
    QString sql = "INSERT INTO accounts(name,role,salt,digest) SELECT ?,?,?,?";
    if (first)
        sql += " WHERE NOT EXISTS(SELECT 1 FROM accounts)";
    if (query(sql, {name, int(role), salt, derive(password, salt)}).numRowsAffected() != 1)
        throw QString("An administrator already exists. Sign in instead.");
}
Session verify(QString name, const QString &password)
{
    auto q = query("SELECT name,role,salt,digest,version,enabled FROM accounts WHERE name=?", {name.trimmed()});
    const bool found = q.next();
    auto hash = derive(password, found ? q.value(2).toByteArray() : QByteArray(16, 0));
    auto stored = found ? q.value(3).toByteArray() : QByteArray(32, 0);
    if (stored.size() != 32)
        throw QString("Invalid account record.");
    unsigned difference = 0;
    for (int i = 0; i < 32; ++i)
        difference |= unsigned(hash[i] ^ stored[i]);
    if (difference || !found || !q.value(5).toBool())
        throw QString("Sign-in failed. Check your username and password.");
    return {{q.value(0).toString(), Role(q.value(1).toInt()), true}, q.value(4).toLongLong(), false};
}
} // namespace
QString label(Role role)
{
    switch (role)
    {
    case Role::Administrator:
        return "Administrator";
    case Role::Accountant:
        return "Accountant";
    case Role::Technician:
        return "Technician";
    case Role::Security:
        return "Security officer";
    }
    throw QString("Unknown role.");
}

void open()
{
    close();
    auto path = QSqlDatabase::database().databaseName();
    const int state=setupState();
    if(state!=0 && state!=registeredId && state!=pendingId)
        throw QString("Unrecognized database application ID.");
    auto db = QSqlDatabase::addDatabase("QSQLITE", connection);
    db.setDatabaseName(path == ":memory:" ? path : QFileInfo(path).dir().filePath("accounts.sqlite"));
    if (state!=0 && !QFileInfo::exists(db.databaseName()))
        throw QString("Local accounts are missing. Restore accounts.sqlite before signing in.");
    if (!db.open())
        throw db.lastError().text();
    if (state==registeredId)
    {
        if (needsSetup())
            throw QString("Local accounts are empty. Restore accounts.sqlite before signing in.");
        return;
    }
    query("CREATE TABLE IF NOT EXISTS accounts("
          "name TEXT PRIMARY KEY NOT NULL COLLATE NOCASE,role INTEGER NOT NULL CHECK(role BETWEEN 0 AND 3),"
          "salt BLOB NOT NULL CHECK(length(salt)=16),digest BLOB NOT NULL CHECK(length(digest)=32),"
          "version INTEGER NOT NULL DEFAULT 1,enabled INTEGER NOT NULL DEFAULT 1 CHECK(enabled IN (0,1)))");
    // Resume after an interrupted commit, including older unmarked installations.
    if(path!=":memory:" && !needsSetup())
        setSetupState(registeredId);
}
void close()
{
    signOut();
    if (QSqlDatabase::contains(connection))
        QSqlDatabase::removeDatabase(connection);
}
bool needsSetup()
{
    auto q = query("SELECT count(*) FROM accounts");
    if (!q.next())
        throw QString("Cannot check local accounts.");
    return !q.value(0).toInt();
}
void setup(QString name, const QString &password)
{
    const bool local=QSqlDatabase::database().databaseName()!=":memory:";
    query("BEGIN IMMEDIATE");
    try
    {
        insert(name, Role::Administrator, password, true);
        // Keep the insert reversible until the residence knows setup started.
        if(local) setSetupState(pendingId);
        query("COMMIT");
    }
    catch(...)
    {
        query("ROLLBACK");
        throw;
    }
    if(local)
    {
        try { setSetupState(registeredId); }
        catch(const QString &)
        {
            throw QString("Administrator saved. Restart the application to finish account setup.");
        }
    }
    signIn(name, password);
}
void signIn(QString name, const QString &password)
{
    signOut();
    session = verify(name, password);
}
void signOut()
{
    session.reset();
}
void demo(Role role)
{
    if (QSqlDatabase::database().databaseName() != ":memory:")
        throw QString("Demo access requires an in-memory database.");
    session = Session{{"Demo", role, true}, 0, true};
}
Account current()
{
    if (!session || (session->demo && QSqlDatabase::database().databaseName() != ":memory:"))
        throw QString("Sign in to continue.");
    if (!session->demo)
    {
        auto q = query("SELECT 1 FROM accounts WHERE name=? AND role=? AND version=? AND enabled=1",
                       {session->account.name, int(session->account.role), session->version});
        if (!q.next())
            throw QString("Your account changed. Please sign in again.");
    }
    return session->account;
}
void require(Role role)
{
    auto active = current().role;
    if (active != Role::Administrator && active != role)
        throw QString("Your role does not allow this action.");
}
QList<Account> accounts()
{
    require(Role::Administrator);
    QList<Account> result;
    auto q = query("SELECT name,role,enabled FROM accounts ORDER BY name");
    while (q.next())
        result.append({q.value(0).toString(), Role(q.value(1).toInt()), q.value(2).toBool()});
    return result;
}
void create(QString name, Role role, const QString &password)
{
    require(Role::Administrator);
    insert(name, role, password, false);
}
void setEnabled(const QString &name, bool enabled)
{
    require(Role::Administrator);
    auto self = current().name;
    if (query("UPDATE accounts SET enabled=?,version=version+1 WHERE name=? AND name<>? "
              "AND EXISTS(SELECT 1 FROM accounts WHERE name=? AND role=0 AND enabled=1 AND version=?)",
              {int(enabled), name, self, self, session->version})
            .numRowsAffected() != 1)
        throw QString("Choose another account.");
}
void changePassword(const QString &oldPassword, const QString &newPassword)
{
    auto active = current();
    verify(active.name, oldPassword);
    auto salt = saltFor(newPassword);
    if (query("UPDATE accounts SET salt=?,digest=?,version=version+1 WHERE name=? AND version=? AND enabled=1",
              {salt, derive(newPassword, salt), active.name, session->version})
            .numRowsAffected() != 1)
        throw QString("Sign in again before changing your password.");
    ++session->version;
}
} // namespace Access
