#pragma once
#include <QDate>
#include <QStringList>
#include <array>

struct DashboardData
{
    QDate today;
    int rooms = 0, occupied = 0, freeBeds = 0, maintenance = 0, outOfService = 0;
    int open = 0, inReview = 0, debtors = 0, missingCharges = 0;
    qint64 outstanding = 0;
    std::array<qint64, 6> receipts{};
    QStringList recent, vacancies, arrivals;
};
DashboardData loadDashboard(QDate today);
