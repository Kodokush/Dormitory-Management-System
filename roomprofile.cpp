#include "roomprofile.h"
#include "access.h"
#include "audit.h"
#include "services.h"
#include "storage.h"
#include <QSqlError>

RoomProfile loadRoomProfile(int id)
{
    Access::require(Access::Role::Technician);
    bool showNames = Access::current().role == Access::Role::Administrator;
    auto q = run(R"(
        SELECT r.capacity,r.occupied,r.free,r.number,r.floor,r.mode,r.status,
               p.name,s.arrival,s.departure,p.id
        FROM active_rooms r
        LEFT JOIN stays s ON s.room=r.id AND ?
        LEFT JOIN residents p ON p.id=s.resident
        WHERE r.id=?
        ORDER BY s.departure IS NULL DESC,s.departure DESC,s.arrival DESC,s.id DESC
    )",
                 {showNames, id});
    if (!q.next())
        throw QString("This room is no longer available. Refresh the room list.");
    RoomProfile result{id,
                       q.value(0).toInt(),
                       q.value(1).toInt(),
                       q.value(2).toInt(),
                       q.value(3).toString(),
                       q.value(4).toString(),
                       q.value(5).toString(),
                       q.value(6).toString(),
                       {},
                       {}};
    do
    {
        if (!showNames || q.isNull(10))
            continue;
        auto name = QString("%1 (#%2)").arg(q.value(7).toString(), q.value(10).toString());
        if (q.isNull(9))
            result.residents << name + "    /    Since " + q.value(8).toString();
        else
            result.history << name + "    /    " + q.value(8).toString() + " to " + q.value(9).toString();
    } while (q.next());
    if (q.lastError().isValid())
        throw q.lastError().text();
    return result;
}

void saveRoomSettings(const RoomProfile &original, QString floor, const QString &mode)
{
    Access::require(Access::Role::Technician);
    if (Access::current().role == Access::Role::Technician && original.floor != floor)
        throw QString("Only administrators can change the floor.");
    floor = floor.trimmed();
    if (floor.size() > 24)
        throw QString("Use at most 24 characters for the floor.");
    if (mode != "In service" && mode != "Maintenance" && mode != "Out of service")
        throw QString("Choose a valid service mode.");
    writeTransaction([&] {
        auto q = run("SELECT number,floor,mode,occupied FROM active_rooms WHERE id=?", {original.id});
        if (!q.next() || q.value(0).toString() != original.number || q.value(1).toString() != original.floor ||
            q.value(2).toString() != original.mode)
            throw EditConflict{};
        if (mode != "In service" && q.value(3).toInt())
            throw QString("Move or check out all residents before closing this room.");
        q.finish();
        run("INSERT INTO room_settings(room,floor,mode) VALUES(?,?,?) "
            "ON CONFLICT(room) DO UPDATE SET floor=excluded.floor,mode=excluded.mode",
            {original.id, floor.isEmpty() ? QString("") : floor, mode});
        Audit::append("Updated room settings", "Room", original.id, original.mode + " to " + mode);
    });
}
