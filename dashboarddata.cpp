#include "access.h"
#include "dashboarddata.h"
#include "rent.h"
#include "reports.h"
#include "storage.h"
#include <QSqlError>
#include <limits>

DashboardData loadDashboard(QDate today)
{
    Access::require(Access::Role::Administrator);
    DashboardData data;
    data.today = today;
    auto first = QDate(today.year(), today.month(), 1).addMonths(-5);
    auto report = paymentReport(first, today);
    for (const auto &row : report.months)
    {
        auto date = QDate::fromString(row.month + "-01", Qt::ISODate);
        int index = (date.year() - first.year()) * 12 + date.month() - first.month();
        data.receipts.at(index) = row.cents;
    }
    for (const auto &row : rentBalances(today))
    {
        auto balance = row.balance();
        if (!balance)
            ++data.missingCharges;
        else if (*balance < 0)
        {
            ++data.debtors;
            auto due = -*balance;
            if (due > std::numeric_limits<qint64>::max() - data.outstanding)
                throw QString("Outstanding total too large.");
            data.outstanding += due;
        }
    }
    auto totals = run(R"(
        SELECT count(*),sum(occupied),sum(free),sum(mode='Maintenance'),sum(mode='Out of service'),
          (SELECT count(*) FROM incidents WHERE status='Open'),
          (SELECT count(*) FROM incidents WHERE status='In review')
        FROM active_rooms
    )");
    if (!totals.next())
        throw QString("Cannot load dashboard totals.");
    data.rooms = totals.value(0).toInt();
    data.occupied = totals.value(1).toInt();
    data.freeBeds = totals.value(2).toInt();
    data.maintenance = totals.value(3).toInt();
    data.outOfService = totals.value(4).toInt();
    data.open = totals.value(5).toInt();
    data.inReview = totals.value(6).toInt();
    auto collect = [](const QString &sql, auto format) {
        auto q = run(sql);
        QStringList result;
        while (q.next())
            result << format(q);
        if (q.lastError().isValid())
            throw q.lastError().text();
        return result;
    };
    data.recent = collect("SELECT name,paid,cents,purpose FROM current_payments p JOIN residents r ON r.id=p.resident "
                          "ORDER BY paid DESC,p.id DESC LIMIT 4",
                          [](const QSqlQuery &q) {
                              return QString("EUR %1    /    %2    /    %3    /    %4")
                                  .arg(rentEuros(q.value(2).toLongLong()), q.value(0).toString(), q.value(3).toString(),
                                       q.value(1).toString());
                          });
    data.vacancies =
        collect("SELECT number,free,capacity FROM active_rooms WHERE free>0 ORDER BY number", [](const QSqlQuery &q) {
            return QString("%1      %2 of %3 beds free")
                .arg(q.value(0).toString(), q.value(1).toString(), q.value(2).toString());
        });
    data.arrivals =
        collect("SELECT name,number,arrival FROM stays JOIN residents ON residents.id=resident JOIN rooms ON "
                "rooms.id=room ORDER BY arrival DESC,stays.id DESC LIMIT 8",
                [](const QSqlQuery &q) {
                    return QString("%1    /    %2    /    %3")
                        .arg(q.value(0).toString(), q.value(1).toString(), q.value(2).toString());
                });
    return data;
}
