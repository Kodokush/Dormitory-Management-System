#pragma once
#include <QSqlQuery>
#include <QString>

namespace Audit
{
void append(const QString &action, const QString &entity, qint64 id, const QString &details = {}, int staffId = 0);
QSqlQuery events();
} // namespace Audit
