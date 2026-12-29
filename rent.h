#pragma once
#include <QDate>
#include <QStringList>
#include <optional>

struct RentBalance
{
    int id;
    QString resident;
    qint64 paid;
    std::optional<qint64> charge;
    QString status;
    QStringList breakdown;
    // Negative balances are outstanding, positive balances are credits.
    std::optional<qint64> balance() const
    {
        if (!charge)
            return std::nullopt;
        return paid - *charge;
    }
};
QList<RentBalance> rentBalances(QDate month, int resident = 0);
struct RateHistory
{
    int id;
    bool personal;
    QString name;
    qint64 revision;
    QStringList entries;
};
RateHistory rateHistory(bool personal, int id);
void saveRate(const RateHistory &original, QDate month, std::optional<qint64> cents);
QString rentEuros(qint64 cents);
