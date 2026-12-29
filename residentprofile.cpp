#include "residentprofile.h"
#include "access.h"
#include "audit.h"
#include "services.h"
#include "storage.h"
#include <QSqlError>

ResidentProfile loadProfile(int resident)
{
    Access::require(Access::Role::Administrator);
    // Separate aggregates prevent a payment from being counted once per incident.
    auto q = run(R"(
SELECT r.name,coalesce(c.phone,''),coalesce(c.email,''),s.id,s.room,rooms.number,s.arrival,
       CAST(julianday(date('now','localtime'))-julianday(s.arrival) AS INTEGER),
       (SELECT coalesce(sum(cents),0) FROM current_payments WHERE resident=r.id),
       (SELECT max(paid) FROM current_payments WHERE resident=r.id),
       (SELECT count(*) FROM incidents WHERE resident_id=r.id),
       (SELECT count(*) FROM incidents WHERE resident_id=r.id AND status!='Resolved')
FROM residents r
LEFT JOIN resident_contacts c ON c.resident=r.id
LEFT JOIN stays s ON s.resident=r.id AND s.departure IS NULL
LEFT JOIN rooms ON rooms.id=s.room
WHERE r.id=?
)",
                 {resident});
    if (!q.next())
    {
        if (q.lastError().isValid())
            throw q.lastError().text();
        throw QString("Resident no longer exists.");
    }
    return {resident,           q.value(0).toString(),   q.value(1).toString(), q.value(2).toString(),
            q.value(3).toInt(), q.value(4).toInt(),      q.value(5).toString(), q.value(6).toString(),
            q.value(7).toInt(), q.value(8).toLongLong(), q.value(9).toString(), q.value(10).toInt(),
            q.value(11).toInt()};
}

void updateProfile(DirectoryService &service, const ResidentProfile &original, QString name, QString phone,
                   QString email)
{
    Access::require(Access::Role::Administrator);
    phone = phone.trimmed();
    email = email.trimmed();
    validateContact(phone, email);
    writeTransaction([&] {
        auto current = loadProfile(original.id);
        if (current.phone != original.phone || current.email != original.email)
            throw EditConflict{};
        service.saveResident(name, Original<QString>{original.id, original.name});
        if (phone.isEmpty() && email.isEmpty())
            run("DELETE FROM resident_contacts WHERE resident=?", {original.id});
        else
            run("INSERT INTO resident_contacts(resident,phone,email) VALUES(?,?,?) "
                "ON CONFLICT(resident) DO UPDATE SET phone=excluded.phone,email=excluded.email",
                {original.id, phone.isEmpty() ? QString("") : phone, email.isEmpty() ? QString("") : email});
    });
}

void moveResident(const ResidentProfile &original, int destination, int staffId)
{
    Access::require(Access::Role::Administrator);
    if (!original.stayId || destination <= 0 || destination == original.roomId)
        throw QString("Choose a different room for an active resident.");
    writeTransaction([&] {
        auto current = loadProfile(original.id);
        if (current.stayId != original.stayId || current.roomId != original.roomId || current.name != original.name)
            throw QString("This stay changed. Reopen the profile before moving the resident.");
        checkOut(original.stayId);
        checkIn(original.id, destination, staffId);
        Audit::append("Moved resident", "Resident", original.id,
                      QString("Room #%1 to #%2").arg(original.roomId).arg(destination), staffId);
    });
}
