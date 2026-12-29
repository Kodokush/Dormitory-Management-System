#include "staydates.h"
#include "access.h"
#include "audit.h"
#include "rent.h"
#include "storage.h"

StayDates loadStayDates(int id)
{
    Access::require(Access::Role::Administrator);
    auto q = run("SELECT resident,room,name,number,arrival,departure FROM stays s JOIN residents r ON r.id=s.resident "
                 "JOIN rooms t ON t.id=s.room WHERE s.id=?",
                 {id});
    if (!q.next())
        throw QString("Stay no longer exists.");
    return {id,
            q.value(0).toInt(),
            q.value(1).toInt(),
            q.value(2).toString(),
            q.value(3).toString(),
            q.value(4).toDate(),
            q.value(5).toDate()};
}

namespace
{
QString iso(QDate date)
{
    return date.isValid() ? date.toString(Qt::ISODate) : QString("Active");
}

QString balance(int id, QDate month)
{
    const auto rows = rentBalances(month, id);
    if (rows.isEmpty())
        return "0.00";
    const auto &row = rows.first();
    auto amount = row.balance();
    return amount ? rentEuros(*amount) : row.status;
}

QStringList applyDates(const StayDates &old, QDate arrival, QDate departure)
{
    const auto now = loadStayDates(old.id);
    if (now.resident != old.resident || now.room != old.room || now.arrival != old.arrival ||
        now.departure != old.departure || now.name != old.name || now.number != old.number)
        throw QString("Stay changed. Reopen it before correcting dates.");
    const auto today = QDate::currentDate();
    if (!arrival.isValid() || arrival.year() < 1 || arrival > today || departure.isValid() != old.departure.isValid() ||
        (departure.isValid() && (departure < arrival || departure > today)))
        throw QString("Use dates no later than today. Keep the stay status and check the date order.");
    if (arrival == old.arrival && departure == old.departure)
        throw QString("Change at least one date.");
    // Nights are half-open intervals. Occupancy can increase only at arrival boundaries.
    auto start = iso(arrival);
    auto stop = iso(departure.isValid() ? departure : today.addDays(1));
    if (start < stop)
    {
        auto conflict = run(R"(
            SELECT id FROM stays WHERE resident=? AND id<>? AND arrival<?
            AND (departure IS NULL OR (departure>arrival AND departure>?)) LIMIT 1
        )",
                            {old.resident, old.id, stop, start});
        if (conflict.next())
            throw QString("Overlaps stay #%1 for this resident.").arg(conflict.value(0).toInt());
        auto full = run(R"(
            WITH others AS (SELECT arrival,departure FROM stays WHERE room=? AND id<>?),
            boundaries(day) AS (SELECT ? UNION SELECT arrival FROM others WHERE arrival>? AND arrival<?)
            SELECT day FROM boundaries WHERE
            (SELECT count(*) FROM others WHERE arrival<=day AND (departure IS NULL OR departure>day))
            >= (SELECT capacity FROM rooms WHERE id=?) ORDER BY day LIMIT 1
        )",
                        {old.room, old.id, start, start, stop, old.room});
        if (full.next())
            throw QString("Room capacity would be exceeded on ") + full.value(0).toString() + ".";
    }

    auto first = arrival == old.arrival ? qMin(departure, old.departure) : qMin(arrival, old.arrival);
    auto last = qMax(arrival, old.arrival);
    if (departure != old.departure)
        last = qMax(last, qMax(departure, old.departure));
    QList<QDate> months;
    QStringList before;
    for (QDate m(first.year(), first.month(), 1); m < last; m = m.addMonths(1))
    {
        if (months.size() >= 120)
            throw QString("Review changes spanning more than ten years in smaller steps.");
        months << m;
        before << balance(old.resident, m);
    }
    run("UPDATE stays SET arrival=?,departure=? WHERE id=?",
        {start, departure.isValid() ? QVariant(stop) : QVariant(), old.id});
    QStringList result{
        QString("%1 to %2  ->  %3 to %4").arg(iso(old.arrival), iso(old.departure), start, iso(departure))};
    for (int i = 0; i < months.size(); ++i)
        result << months[i].toString("yyyy-MM") + "      " + before[i] + "  ->  " + balance(old.resident, months[i]);
    return result;
}
} // namespace

QStringList previewDates(const StayDates &original, QDate arrival, QDate departure)
{
    Access::require(Access::Role::Administrator);
    QStringList result;
    writeTransaction([&] {
        run("SAVEPOINT date_preview");
        result = applyDates(original, arrival, departure);
        run("ROLLBACK TO date_preview");
        run("RELEASE date_preview");
    });
    return result;
}

void correctDates(const StayDates &original, QDate arrival, QDate departure, const QStringList &preview)
{
    Access::require(Access::Role::Administrator);
    writeTransaction([&] {
        auto current = applyDates(original, arrival, departure);
        if (current != preview)
            throw QString("Balances changed. Preview the correction again.");
        Audit::append("Corrected dates", "Stay", original.id, current.first());
    });
}
