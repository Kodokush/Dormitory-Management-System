#include "rent.h"
#include "access.h"
#include "archive.h"
#include "audit.h"
#include "storage.h"
#include <QSqlError>

QString rentEuros(qint64 cents)
{
    return (cents < 0 ? QString("-") : QString()) + QString::number(qAbs(cents / 100)) + "." +
           QString::number(qAbs(cents % 100)).rightJustified(2, '0');
}

RateHistory rateHistory(bool personal, int id)
{
    Access::require(Access::Role::Accountant);
    auto q = run(personal ? "SELECT name,h.id,effective,cents,created FROM residents r LEFT JOIN rent_rates h ON "
                            "h.resident=r.id WHERE r.id=? ORDER BY effective DESC,h.id DESC"
                          : "SELECT number,h.id,effective,cents,created FROM rooms r LEFT JOIN rent_rates h ON "
                            "h.room=r.id WHERE r.id=? ORDER BY effective DESC,h.id DESC",
                 {id});
    RateHistory result{id, personal, {}, 0, {}};
    while (q.next())
    {
        result.name = q.value(0).toString();
        if (q.isNull(1))
            continue;
        result.revision = qMax(result.revision, q.value(1).toLongLong());
        QString rate = q.isNull(3) ? QString("Room rate") : "EUR " + rentEuros(q.value(3).toLongLong());
        result.entries << q.value(2).toString() + "    /    " + rate + "    /    " + q.value(4).toString() + " UTC";
    }
    if (q.lastError().isValid())
        throw q.lastError().text();
    if (result.name.isEmpty())
        throw QString("This record no longer exists.");
    return result;
}

void saveRate(const RateHistory &original, QDate month, std::optional<qint64> cents)
{
    Access::require(Access::Role::Accountant);
    if (!month.isValid() || (!original.personal && !cents) || (cents && (*cents < 0 || *cents > 100000000)))
        throw QString("Choose a valid month and rate.");
    writeTransaction([&] {
        Archive::requireActive(original.personal ? Archive::Kind::Resident : Archive::Kind::Room, original.id);
        auto current = rateHistory(original.personal, original.id);
        if (current.name != original.name || current.revision != original.revision ||
            current.entries != original.entries)
            throw QString("Rates have changed. Reopen the history before saving.");
        auto rate = run(original.personal ? "INSERT INTO rent_rates(resident,effective,cents) VALUES(?,?,?)"
                                          : "INSERT INTO rent_rates(room,effective,cents) VALUES(?,?,?)",
                        {original.id, month.toString("yyyy-MM"), cents ? QVariant(*cents) : QVariant()});
        Audit::append("Set rate", "Rate", rate.lastInsertId().toLongLong(),
                      QString("%1 #%2 from %3, %4")
                          .arg(original.personal ? "Resident" : "Room")
                          .arg(original.id)
                          .arg(month.toString("yyyy-MM"), cents ? "EUR " + rentEuros(*cents) : QString("room rate")));
    });
}

QList<RentBalance> rentBalances(QDate month, int resident)
{
    Access::require(Access::Role::Accountant);
    QDate first(month.year(), month.month(), 1);
    auto end = first.addMonths(1);
    if (!first.isValid() || end.year() > 9999)
        throw QString("Choose a valid billing month.");
    auto period = first.toString("yyyy-MM");
    // Aggregate receipts before joining stays. A room move must never duplicate a payment.
    auto q = run(R"(
        WITH receipts AS (
            SELECT resident,sum(cents) AS paid FROM current_payments
            WHERE purpose='Rent' AND period=? GROUP BY resident
        )
        SELECT r.id,r.name,coalesce(paid,0),rooms.number,s.arrival,s.departure,
          (SELECT cents FROM rent_rates WHERE resident=r.id AND effective<=? ORDER BY effective DESC,id DESC LIMIT 1),
          (SELECT cents FROM rent_rates WHERE room=s.room AND effective<=? ORDER BY effective DESC,id DESC LIMIT 1)
        FROM residents r LEFT JOIN receipts p ON p.resident=r.id
        LEFT JOIN stays s ON s.resident=r.id AND s.arrival<? AND (s.departure IS NULL OR s.departure>?)
                         AND (s.departure IS NULL OR s.departure>s.arrival)
        LEFT JOIN rooms ON rooms.id=s.room
        WHERE (s.id IS NOT NULL OR p.resident IS NOT NULL) AND (?=0 OR r.id=?)
        ORDER BY r.name,r.id,s.arrival,s.id
    )",
                 {period, period, period, end.toString(Qt::ISODate), first.toString(Qt::ISODate), resident, resident});
    QList<RentBalance> rows;
    QDate previousEnd;
    qint64 weighted = 0;
    const int days = first.daysInMonth();
    while (q.next())
    {
        int id = q.value(0).toInt();
        if (rows.isEmpty() || rows.last().id != id)
        {
            rows.append(RentBalance{id, q.value(1).toString(), q.value(2).toLongLong(), 0, {}, {}});
            previousEnd = first;
            weighted = 0;
        }
        auto &row = rows.last();
        if (q.isNull(3))
        {
            row.status = "No stay";
            continue;
        }
        auto start = qMax(first, q.value(4).toDate());
        auto stop = q.isNull(5) ? end : qMin(end, q.value(5).toDate());
        auto nights = start.daysTo(stop);
        bool personal = !q.isNull(6);
        auto rate = q.value(personal ? 6 : 7);
        row.breakdown << q.value(3).toString() + "    /    " + QString::number(nights) + " of " +
                             QString::number(days) + " nights    /    " +
                             (rate.isNull()
                                  ? QString("Missing rate")
                                  : "EUR " + rentEuros(rate.toLongLong()) + (personal ? " personal" : " room rate"));
        if (start < previousEnd || nights <= 0)
        {
            row.charge.reset();
            row.status = "Check stays";
        }
        else if (rate.isNull() && row.charge)
        {
            row.charge.reset();
            row.status = "Missing rate";
        }
        previousEnd = stop;
        if (!row.charge)
            continue;
        weighted += rate.toLongLong() * nights;
        // Round once per resident, after combining all rooms for this month.
        row.charge = (weighted + days / 2) / days;
        row.status = row.paid == *row.charge  ? "Paid"
                     : row.paid > *row.charge ? "Overpaid"
                     : row.paid               ? "Partial"
                                              : "Unpaid";
    }
    if (q.lastError().isValid())
        throw q.lastError().text();
    return rows;
}
