#include "archive.h"
#include "access.h"
#include "audit.h"
#include "storage.h"

namespace
{
struct Directory
{
    QString entity, table, column, label;
};
Directory directory(Archive::Kind kind)
{
    using Archive::Kind;
    switch (kind)
    {
    case Kind::Room:
        return {"Room", "rooms", "room", "number"};
    case Kind::Resident:
        return {"Resident", "residents", "resident", "name"};
    case Kind::Staff:
        return {"Staff", "staff", "employee", "name"};
    }
    throw QString("Unknown directory.");
}
} // namespace

void Archive::requireActive(Kind kind, int id)
{
    if (run("SELECT 1 FROM archive WHERE " + directory(kind).column + "=?", {id}).next())
        throw QString("This record is archived. Restore it before using it again.");
}

QSqlQuery Archive::entries(Kind kind)
{
    Access::require(Access::Role::Administrator);
    const auto d = directory(kind);
    return run(QString("SELECT t.id AS ID,t.%1 AS Record,a.archived AS 'Archived (UTC)' FROM archive a JOIN %2 t ON "
                       "t.id=a.%3 ORDER BY a.archived DESC,t.id")
                   .arg(d.label, d.table, d.column));
}

void Archive::change(Kind kind, int id, const QString &label, bool restore)
{
    Access::require(Access::Role::Administrator);
    const auto d = directory(kind);
    writeTransaction([&] {
        if (!run(QString("SELECT 1 FROM %1 WHERE id=? AND %2 COLLATE BINARY=?").arg(d.table, d.label), {id, label})
                 .next())
            throw QString("This record changed. Refresh the list and try again.");
        if (restore)
        {
            if (run("DELETE FROM archive WHERE " + d.column + "=?", {id}).numRowsAffected() != 1)
                throw QString("This record is no longer archived.");
        }
        else
        {
            requireActive(kind, id);
            run("INSERT INTO archive(" + d.column + ") VALUES(?)", {id});
        }
        Audit::append(restore ? "Restored" : "Archived", d.entity, id);
    });
}
