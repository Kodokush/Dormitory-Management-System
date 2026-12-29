#pragma once
#include <QSqlQuery>
namespace Archive
{
enum class Kind
{
    Room,
    Resident,
    Staff
};
void requireActive(Kind kind, int id);
void change(Kind kind, int id, const QString &label, bool restore);
QSqlQuery entries(Kind kind);
} // namespace Archive
