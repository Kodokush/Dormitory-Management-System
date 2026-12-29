#pragma once
#include <QString>

namespace Backup
{
void create(const QString &destination);
// Returns the path of the automatic pre-restore snapshot.
QString restore(const QString &source);
} // namespace Backup
