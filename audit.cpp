#include "audit.h"
#include "access.h"
#include "storage.h"

void Audit::append(const QString &action, const QString &entity, qint64 id, const QString &details, int staffId)
{
    auto actor = Access::current();
    QString staff = "";
    if (staffId)
    {
        auto q = run("SELECT name FROM staff WHERE id=?", {staffId});
        if (!q.next())
            throw QString("The selected staff member no longer exists. Reopen this form.");
        staff = q.value(0).toString() + QString(" (#%1)").arg(staffId);
    }
    run("INSERT INTO audit_log(actor,role,action,entity,record_id,responsible,details) VALUES(?,?,?,?,?,?,?)",
        {actor.name, Access::label(actor.role), action, entity, id, staff, details.isEmpty() ? QString("") : details});
}

QSqlQuery Audit::events()
{
    Access::require(Access::Role::Administrator);
    return run(R"sql(
        SELECT recorded AS "Time (UTC)", actor AS "Operator", role AS Role, action AS "Action",
            entity || ' #' || record_id AS "Record", responsible AS "Responsible staff", details AS Details
        FROM audit_log ORDER BY id DESC
    )sql");
}
