#pragma once
#include <QStringList>

namespace Access
{
enum class Role
{
    Administrator,
    Accountant,
    Technician,
    Security
};
QString label(Role role);
struct Account
{
    QString name;
    Role role;
    bool enabled;
};
void open();
void close();
bool needsSetup();
void setup(QString name, const QString &password);
void signIn(QString name, const QString &password);
void signOut();
void demo(Role role);
Account current();
void require(Role role);
QList<Account> accounts();
void create(QString name, Role role, const QString &password);
void setEnabled(const QString &name, bool enabled);
void changePassword(const QString &oldPassword, const QString &newPassword);
} // namespace Access
