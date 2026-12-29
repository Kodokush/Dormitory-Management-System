#pragma once
#include <QStringList>

struct RoomProfile
{
    int id, capacity, occupied, freeBeds;
    QString number, floor, mode, status;
    QStringList residents, history;
};

RoomProfile loadRoomProfile(int id);
void saveRoomSettings(const RoomProfile &original, QString floor, const QString &mode);
