#pragma once
#include <QDate>
#include <QStringList>

struct StayDates
{
    int id, resident, room;
    QString name, number;
    QDate arrival, departure;
};
StayDates loadStayDates(int id);
QStringList previewDates(const StayDates &original, QDate arrival, QDate departure);
void correctDates(const StayDates &original, QDate arrival, QDate departure, const QStringList &preview);
