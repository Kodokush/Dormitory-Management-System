#include "services.h"
#include "access.h"
#include "archive.h"
#include "audit.h"
#include "storage.h"
#include <QRegularExpression>

void DirectoryService::saveRoom(QString number, int beds, std::optional<Original<Room>> original)
{
    Access::require(Access::Role::Administrator);
    number = number.trimmed();
    if (number.isEmpty())
        throw QString("Enter a room number.");
    if (beds < 1)
        throw QString("Enter at least one bed.");
    repository.storeRoom({number, beds}, original);
}

void DirectoryService::saveResident(QString name, std::optional<Original<QString>> original)
{
    Access::require(Access::Role::Administrator);
    name = name.trimmed();
    if (name.isEmpty())
        throw QString("Enter the resident's full name.");
    repository.storeResident(name, original);
}

void checkIn(int resident, int room, int staffId)
{
    Access::require(Access::Role::Administrator);
    try
    {
        writeSavepoint([&] {
            Archive::requireActive(Archive::Kind::Resident, resident);
            Archive::requireActive(Archive::Kind::Room, room);
            if (staffId)
                Archive::requireActive(Archive::Kind::Staff, staffId);
            auto id = run("INSERT INTO stays(resident,room) VALUES(?,?)", {resident, room}).lastInsertId().toLongLong();
            Audit::append("Checked in", "Stay", id, QString("Resident #%1, room #%2").arg(resident).arg(room), staffId);
            if (staffId)
                run("INSERT INTO assignments(stay,staff_id) VALUES(?,?)", {id, staffId});
        });
    }
    catch (const QString &error)
    {
        if (error.contains("Room unavailable"))
            throw QString("This room is no longer in service. Choose another room.");
        if (error.contains("Room is full"))
            throw QString("This room has no available beds.");
        if (error.contains("UNIQUE constraint failed: stays.resident"))
            throw QString("This resident already has an active stay.");
        throw;
    }
}
void checkOut(int id)
{
    Access::require(Access::Role::Administrator);
    writeSavepoint([&] {
        auto q = run("UPDATE stays SET departure=date('now','localtime') WHERE id=? AND departure IS NULL", {id});
        if (q.numRowsAffected() != 1)
            throw QString("This stay has already ended.");
        Audit::append("Checked out", "Stay", id);
    });
}

void saveStaff(StaffMember member, std::optional<Original<StaffMember>> original)
{
    Access::require(Access::Role::Administrator);
    member.name = member.name.trimmed();
    member.phone = member.phone.trimmed();
    member.email = member.email.trimmed();
    if (member.name.isEmpty())
        throw QString("Enter the staff member's full name.");
    validateContact(member.phone, member.email);
    if (!run("SELECT 1 FROM positions WHERE id=?", {member.positionId}).next())
        throw QString("Choose a valid position.");
    QVariantList values{member.name, member.positionId, member.phone.isEmpty() ? QString("") : member.phone,
                        member.email.isEmpty() ? QString("") : member.email};
    writeSavepoint([&] {
        qint64 id = original ? original->id : 0;
        if (!original)
            id = run("INSERT INTO staff(name,position_id,phone,email) VALUES(?,?,?,?)", values)
                     .lastInsertId()
                     .toLongLong();
        else
        {
            Archive::requireActive(Archive::Kind::Staff, original->id);
            const auto &old = original->value;
            values << original->id << old.name << old.positionId << old.phone << old.email;
            if (run("UPDATE staff SET name=?,position_id=?,phone=?,email=? WHERE id=? "
                    "AND name=? AND position_id=? AND phone=? AND email=?",
                    values)
                    .numRowsAffected() != 1)
                throw EditConflict{};
        }
        Audit::append(original ? "Updated" : "Created", "Staff", id);
    });
}

void saveIncident(const Incident &incident, std::optional<Original<Incident>> original)
{
    Access::require(Access::Role::Security);
    if (!incident.date.isValid() || incident.date > QDate::currentDate())
        throw QString("Choose today or an earlier date.");
    if (incident.details.trimmed().isEmpty())
        throw QString("Describe what happened.");
    if (incident.resident <= 0 || incident.staff <= 0)
        throw QString("Choose a resident and a staff member.");
    QVariantList values{
        incident.resident,          incident.staff, incident.date.toString(Qt::ISODate), incident.category,
        incident.details.trimmed(), incident.status};
    writeSavepoint([&] {
        qint64 id = original ? original->id : 0;
        Archive::requireActive(Archive::Kind::Resident, incident.resident);
        Archive::requireActive(Archive::Kind::Staff, incident.staff);
        if (!original)
            id = run("INSERT INTO incidents(resident_id,staff_id,occurred,category,details,status) VALUES(?,?,?,?,?,?)",
                     values)
                     .lastInsertId()
                     .toLongLong();
        else
        {
            const auto &old = original->value;
            values << original->id << old.resident << old.staff << old.date.toString(Qt::ISODate) << old.category
                   << old.details << old.status;
            if (run("UPDATE incidents SET resident_id=?,staff_id=?,occurred=?,category=?,details=?,status=? WHERE id=? "
                    "AND resident_id=? AND staff_id=? AND occurred=? AND category=? AND details=? AND status=?",
                    values)
                    .numRowsAffected() != 1)
                throw EditConflict{};
        }
        Audit::append(original ? "Updated" : "Created", "Incident", id, incident.status, incident.staff);
    });
}

void validateContact(const QString &phoneText, const QString &emailText)
{
    static const QRegularExpression email(R"(^[^@\s]+@[^@\s]+\.[^@\s]+$)");
    static const QRegularExpression phone(R"(^\+?[0-9 ()/-]+$)");
    if (!emailText.isEmpty() && !email.match(emailText).hasMatch())
        throw QString("Enter an email such as name@example.org or leave it blank.");
    if (!phoneText.isEmpty() &&
        (!phone.match(phoneText).hasMatch() || phoneText.count(QRegularExpression("[0-9]")) < 3))
        throw QString("Enter a phone number with at least three digits or leave it blank.");
}
