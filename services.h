#pragma once
#include "directoryrepository.h"
#include "payments.h"
#include <QDate>

class DirectoryService
{
    DirectoryRepository &repository;

  public:
    explicit DirectoryService(DirectoryRepository &repository) : repository(repository)
    {
    }
    void saveRoom(QString number, int beds, std::optional<Original<Room>> original = std::nullopt);
    void saveResident(QString name, std::optional<Original<QString>> original = std::nullopt);
};
void checkIn(int resident, int room, int staffId = 0);
void checkOut(int id);

struct StaffMember
{
    QString name;
    int positionId;
    QString phone;
    QString email;
};
void saveStaff(StaffMember member, std::optional<Original<StaffMember>> original = std::nullopt);
struct Incident
{
    int resident;
    int staff;
    QDate date;
    QString category;
    QString details;
    QString status;
};
void saveIncident(const Incident &incident, std::optional<Original<Incident>> original = std::nullopt);

void validateContact(const QString &phoneText, const QString &emailText);
