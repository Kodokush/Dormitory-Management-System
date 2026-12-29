#pragma once
#include <QString>
class DirectoryService;

struct ResidentProfile
{
    int id = 0;
    QString name, phone, email;
    int stayId = 0, roomId = 0;
    QString room, arrival;
    int days = 0;
    qint64 totalCents = 0;
    QString lastPayment;
    int incidentCount = 0, openCount = 0;
};

ResidentProfile loadProfile(int resident);
void updateProfile(DirectoryService &service, const ResidentProfile &original, QString name, QString phone,
                   QString email);
void moveResident(const ResidentProfile &original, int destination, int staffId = 0);
