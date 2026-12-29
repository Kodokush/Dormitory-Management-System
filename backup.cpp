#include "backup.h"
#include "access.h"
#include "audit.h"
#include "storage.h"
#include <QtSql>

namespace
{
// Parent tables precede their dependants. Delete in reverse order.
const QStringList tables = {"positions",     "residents",        "rooms",      "staff",
                            "stays",         "payments",         "incidents",  "resident_contacts",
                            "room_settings", "payment_versions", "rent_rates", "assignments",
                            "audit_log",     "payment_dates",    "archive"};

QString livePath()
{
    auto db = QSqlDatabase::database();
    if (!db.isOpen() || db.databaseName() == ":memory:")
        throw QString("Backups require a local database.");
    return QFileInfo(db.databaseName()).canonicalFilePath();
}

QSqlQuery query(const QSqlDatabase &db, const QString &sql)
{
    QSqlQuery q(db);
    if (!q.exec(sql))
        throw q.lastError().text();
    return q;
}

QVariant first(const QSqlDatabase &db, const QString &sql)
{
    auto q = query(db, sql);
    if (!q.next())
        throw QString("The database could not be verified.");
    return q.value(0);
}

// The Qt connection registry outlives local handles. Remove the named connection
// only after the queries and the last database handle are gone.
class ReadOnlyFile
{
    const QString name = QUuid::createUuid().toString();

  public:
    ReadOnlyFile() = default;
    Q_DISABLE_COPY(ReadOnlyFile)
    QSqlDatabase open(const QString &path) const
    {
        auto db = QSqlDatabase::addDatabase("QSQLITE", name);
        db.setConnectOptions("QSQLITE_OPEN_READONLY");
        db.setDatabaseName(path);
        if (!db.open())
            throw db.lastError().text();
        query(db, "PRAGMA trusted_schema=OFF");
        if (!db.transaction())
            throw db.lastError().text();
        return db;
    }
    ~ReadOnlyFile()
    {
        QSqlDatabase::removeDatabase(name);
    }
};

// The legacy rooms table lacked the nonblank number check. Both layouts use
// unquoted identifiers and no string literals. All other tables stay strict.
bool compatibleDefinition(const QString &table, const QString &source, const QString &live)
{
    if (source == live)
        return true;
    if (table != "rooms")
        return false;
    auto known = [](QString sql) {
        sql = sql.simplified();
        sql.replace(QRegularExpression(R"(\s*([(),>])\s*)"), "\\1");
        const QString prefix = "CREATE TABLE rooms(id INTEGER PRIMARY KEY,number TEXT NOT NULL UNIQUE COLLATE NOCASE";
        const QString suffix = ",capacity INTEGER NOT NULL CHECK(capacity>0))";
        return sql == prefix + suffix || sql == prefix + " CHECK(length(trim(number))>0)" + suffix;
    };
    return known(source) && known(live);
}

QStringList verify(const QSqlDatabase &source)
{
    int version = first(source, "PRAGMA user_version").toInt();
    auto included = tables;
    if (version == 1)
        included.removeAll("resident_contacts");
    if (version < 3)
        included.removeAll("room_settings");
    if (version < 4)
        included.removeAll("payment_versions");
    if (version < 5)
        included.removeAll("rent_rates");
    if (version < 8)
        included.removeAll("archive");
    if (version < 7)
        included.removeAll("payment_dates");
    if (version < 6)
    {
        included.removeAll("assignments");
        included.removeAll("audit_log");
    }
    if (version < 1 || version > 8)
        throw QString("Select a version 1, 2, 3, 4, 5, 6, 7 or 8 Dormitory Manager backup.");
    if (first(source, "PRAGMA integrity_check").toString() != "ok")
        throw QString("Database integrity check failed.");
    if (query(source, "PRAGMA foreign_key_check").next())
        throw QString("The backup contains broken references.");
    auto live = QSqlDatabase::database();
    for (const auto &table : included)
    {
        const QString definition = "SELECT sql FROM sqlite_master WHERE type='table' AND name='" + table + "'";
        if (!compatibleDefinition(table, first(source, definition).toString(), first(live, definition).toString()))
            throw QString("Incompatible table: ") + table;
    }
    if (first(source, "SELECT count(*) FROM sqlite_master WHERE type='table' AND name NOT LIKE 'sqlite_%'").toInt() !=
        included.size())
        throw QString("Unexpected tables in the backup.");
    // Old databases can contain rows written before validation triggers existed.
    const QString invalid = R"(
        SELECT EXISTS(SELECT 1 FROM payments WHERE typeof(cents) <> 'integer'
                       OR date(paid,'+0 days') IS NOT paid)
            OR EXISTS(SELECT 1 FROM rooms WHERE typeof(capacity) <> 'integer' OR capacity<=0 OR length(trim(number))=0)
            OR EXISTS(SELECT 1 FROM stays WHERE date(arrival,'+0 days') IS NOT arrival
                       OR date(departure,'+0 days') IS NOT departure)
            OR EXISTS(SELECT 1 FROM incidents WHERE occurred > date('now','localtime')
                       OR date(occurred,'+0 days') IS NOT occurred)
            OR EXISTS(SELECT resident FROM stays WHERE departure IS NULL GROUP BY resident HAVING count(*) > 1)
            OR EXISTS(SELECT room FROM stays JOIN rooms ON rooms.id=room
                       WHERE departure IS NULL GROUP BY room HAVING count(*) > max(capacity))
    )";
    if (first(source, invalid).toBool())
        throw QString("The database contains records that cannot be restored under the current validation rules.");
    if (version >= 3 && first(source, "SELECT EXISTS(SELECT 1 FROM stays JOIN room_settings USING(room) "
                                      "WHERE departure IS NULL AND mode <> 'In service')")
                            .toBool())
        throw QString("An unavailable room contains active stays.");
    return included;
}

void copyRecords(const QSqlDatabase &source, const QString &table)
{
    auto rows = query(source, "SELECT * FROM " + table);
    QStringList placeholders;
    for (int i = 0; i < rows.record().count(); ++i)
        placeholders << "?";
    QSqlQuery insert;
    if (!insert.prepare("INSERT INTO " + table + " VALUES (" + placeholders.join(",") + ")"))
        throw insert.lastError().text();
    while (rows.next())
    {
        for (int i = 0; i < placeholders.size(); ++i)
            insert.bindValue(i, rows.value(i));
        if (!insert.exec())
            throw insert.lastError().text();
    }
    if (rows.lastError().isValid())
        throw rows.lastError().text();
}
} // namespace

void Backup::create(const QString &destination)
{
    Access::require(Access::Role::Administrator);
    livePath();
    QFileInfo target(destination);
    if (destination.isEmpty() || target.exists() || target.isSymLink())
        throw QString("Choose a new file name. Existing files are never replaced.");
    QTemporaryDir stage(target.absolutePath() + "/.dormitory-XXXXXX");
    if (!stage.isValid())
        throw QString("Cannot create a temporary folder at this location.");
    auto path = stage.filePath("snapshot.sqlite");
    run("VACUUM main INTO ?", {path});
    {
        ReadOnlyFile connection;
        auto snapshot = connection.open(path);
        verify(snapshot);
    }
    QFile file(path);
    if (!file.rename(target.absoluteFilePath()))
        throw file.errorString();
}

QString Backup::restore(const QString &source)
{
    Access::require(Access::Role::Administrator);
    auto live = livePath();
    QFileInfo input(source);
    if (!input.isFile() || input.size() == 0 || input.canonicalFilePath() == live)
        throw QString("Choose a separate, non-empty backup file.");
    ReadOnlyFile connection;
    auto snapshot = connection.open(input.absoluteFilePath());
    auto included = verify(snapshot);
    auto db = QSqlDatabase::database();
    auto revision = first(db, "PRAGMA data_version");
    QDir directory(QFileInfo(live).absolutePath());
    if (!directory.mkpath("backups"))
        throw QString("Cannot create the recovery folder.");
    auto recovery =
        directory.filePath("backups/before-restore-" + QDateTime::currentDateTimeUtc().toString("yyyyMMdd-HHmmss-zzz") +
                           "-" + QUuid::createUuid().toString(QUuid::WithoutBraces) + ".sqlite");
    create(recovery);
    run("BEGIN IMMEDIATE");
    try
    {
        // An external writer may have committed between the snapshot and the lock.
        if (first(db, "PRAGMA data_version") != revision)
            throw QString("The database changed. Close other instances and try again.");
        for (auto it = tables.crbegin(); it != tables.crend(); ++it)
            run("DELETE FROM " + *it);
        for (const auto &table : included)
            copyRecords(snapshot, table);
        if (run("PRAGMA foreign_key_check").next())
            throw QString("Restored data contains broken references.");
        Audit::append("Restored backup", "Database", 1,
                      QString("Source schema v%1").arg(first(snapshot, "PRAGMA user_version").toInt()));
        run("COMMIT");
    }
    catch (...)
    {
        db.rollback();
        throw;
    }
    return recovery;
}
