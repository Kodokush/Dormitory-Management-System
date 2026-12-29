#include "directoryrepository.h"
#include "access.h"
#include "archive.h"
#include "audit.h"
#include "storage.h"

void SqlDirectoryRepository::storeRoom(const Room &room, const std::optional<Original<Room>> &original)
{
    Access::require(Access::Role::Administrator);
    const auto &number = room.number;
    const int beds = room.capacity;
    try
    {
        writeSavepoint([&] {
            qint64 id = original ? original->id : 0;
            if (original)
                Archive::requireActive(Archive::Kind::Room, original->id);
            if (!original)
                id = run("INSERT INTO rooms(number,capacity) VALUES(?,?)", {number, beds}).lastInsertId().toLongLong();
            else if (run("UPDATE rooms SET number=?,capacity=? WHERE id=? AND number COLLATE BINARY=? AND capacity=?",
                         {number, beds, original->id, original->value.number, original->value.capacity})
                         .numRowsAffected() != 1)
                throw EditConflict{};
            Audit::append(original ? "Updated" : "Created", "Room", id, QString("%1 beds").arg(beds));
        });
    }
    catch (const QString &error)
    {
        if (error.contains("UNIQUE constraint failed: rooms.number"))
            throw QString("That room number is already in use.");
        if (error.contains("Capacity below occupancy"))
            throw QString("Check residents out before reducing the number of beds.");
        throw;
    }
}

void SqlDirectoryRepository::storeResident(const QString &name, const std::optional<Original<QString>> &original)
{
    Access::require(Access::Role::Administrator);
    writeSavepoint([&] {
        qint64 id = original ? original->id : 0;
        if (original)
            Archive::requireActive(Archive::Kind::Resident, original->id);
        if (!original)
            id = run("INSERT INTO residents(name) VALUES(?)", {name}).lastInsertId().toLongLong();
        else if (run("UPDATE residents SET name=? WHERE id=? AND name=?", {name, original->id, original->value})
                     .numRowsAffected() != 1)
            throw EditConflict{};
        Audit::append(original ? "Updated" : "Created", "Resident", id);
    });
}

QString SqlDirectoryRepository::roomsQuery()
{
    return "SELECT id AS ID, number AS Room, capacity AS Capacity, free AS 'Available beds',floor AS Floor,status AS "
           "Status FROM active_rooms "
           "ORDER BY number";
}

QString SqlDirectoryRepository::residentsQuery()
{
    return "SELECT r.id AS ID, name AS Resident, COALESCE(number,'Unassigned') AS Room FROM active_residents r LEFT "
           "JOIN "
           "stays "
           "s "
           "ON r.id=s.resident AND departure IS NULL LEFT JOIN rooms ON rooms.id=s.room ORDER BY name";
}
