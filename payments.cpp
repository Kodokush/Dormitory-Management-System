#include "payments.h"
#include "access.h"
#include "archive.h"
#include "audit.h"
#include "storage.h"
#include <QDate>
#include <QSqlError>

namespace
{
void validate(const PaymentDetails &data)
{
    if (data.cents <= 0)
        throw QString("Enter a positive payment amount.");
    if (!data.period.isEmpty() &&
        (data.period.size() != 7 || !QDate::fromString(data.period + "-01", "yyyy-MM-dd").isValid()))
        throw QString("Enter the billing month as YYYY-MM or leave it blank.");
}

void appendVersion(int id, int revision, const PaymentDetails &data, const QString &reason)
{
    run("INSERT INTO payment_versions(payment,revision,cents,method,purpose,period,reason) VALUES(?,?,?,?,?,?,?)",
        {id, revision, revision ? QVariant(data.cents) : QVariant(), data.method, data.purpose,
         data.period.isEmpty() ? QString("") : data.period, reason});
}
} // namespace

void recordPayment(int resident, int cents)
{
    Access::require(Access::Role::Accountant);
    recordPayment(resident, PaymentDetails{cents});
}

void recordPayment(int resident, PaymentDetails data, int staffId)
{
    Access::require(Access::Role::Accountant);
    validate(data);
    writeTransaction([&] {
        Archive::requireActive(Archive::Kind::Resident, resident);
        if (staffId)
            Archive::requireActive(Archive::Kind::Staff, staffId);
        int id = run("INSERT INTO payments(resident,cents) VALUES(?,?)", {resident, data.cents}).lastInsertId().toInt();
        appendVersion(id, 0, data, "");
        Audit::append("Recorded payment", "Payment", id,
                      QString("Resident #%1, %2 cents").arg(resident).arg(data.cents), staffId);
        if (staffId)
            run("INSERT INTO assignments(payment,staff_id) VALUES(?,?)", {id, staffId});
    });
}

PaymentSnapshot loadPayment(int id)
{
    Access::require(Access::Role::Accountant);
    auto q = run(R"(
        SELECT p.resident,r.name,p.paid,coalesce(v.revision,0),coalesce(v.cents,p.cents),
               coalesce(v.method,'Unspecified'),coalesce(v.purpose,'Unspecified'),coalesce(v.period,''),
               v.created,v.reason
        FROM payments p JOIN residents r ON r.id=p.resident
        LEFT JOIN payment_versions v ON v.payment=p.id AND v.revision=0 WHERE p.id=?
        UNION ALL
        SELECT p.resident,r.name,coalesce(d.paid,p.paid),v.revision,v.cents,v.method,v.purpose,v.period,v.created,v.reason
        FROM payments p JOIN residents r ON r.id=p.resident
        JOIN payment_versions v ON v.payment=p.id LEFT JOIN payment_dates d ON d.payment=p.id AND d.revision=v.revision WHERE p.id=? AND v.revision>0
        ORDER BY 4
    )",
                 {id, id});
    PaymentSnapshot result{};
    result.id = id;
    while (q.next())
    {
        result.resident = q.value(0).toInt();
        result.name = q.value(1).toString();
        result.paid = q.value(2).toString();
        result.revision = q.value(3).toInt();
        auto &d = result.details;
        d = {q.value(4).toLongLong(), q.value(5).toString(), q.value(6).toString(), q.value(7).toString()};
        QString title = result.revision
                            ? QString("Correction #%1    %2 UTC").arg(result.revision).arg(q.value(8).toString()) +
                                  "    /    Paid " + result.paid
                            : "Original    " + result.paid;
        QString line = title + "\nEUR " + QString::number(d.cents / 100) + "." +
                       QString::number(d.cents % 100).rightJustified(2, '0') + "    /    " + d.method + "    /    " +
                       d.purpose;
        if (!d.period.isEmpty())
            line += "    /    Billing month " + d.period;
        if (result.revision)
            line += "\nReason: " + q.value(9).toString();
        result.history.prepend(line);
    }
    if (q.lastError().isValid())
        throw q.lastError().text();
    if (result.history.isEmpty())
        throw QString("Payment no longer exists. Refresh the list.");
    return result;
}

void correctPayment(const PaymentSnapshot &original, PaymentDetails data, QString reason, QString paid)
{
    Access::require(Access::Role::Accountant);
    validate(data);
    if (paid.isNull())
        paid = original.paid;
    auto date = QDate::fromString(paid, Qt::ISODate);
    if (!date.isValid() || date.toString(Qt::ISODate) != paid || date > QDate::currentDate())
        throw QString("Use a valid payment date no later than today.");
    reason = reason.trimmed();
    if (reason.isEmpty() || reason.size() > 300)
        throw QString("Enter a reason of 1 to 300 characters.");
    writeTransaction([&] {
        auto current = loadPayment(original.id);
        auto &d = current.details;
        auto same = [&](const PaymentDetails &other) {
            return d.cents == other.cents && d.method == other.method && d.purpose == other.purpose &&
                   d.period == other.period;
        };
        if (current.revision != original.revision || current.resident != original.resident ||
            current.paid != original.paid || current.name != original.name || !same(original.details))
            throw QString("The payment changed. Reopen it before making a correction.");
        if (same(data) && paid == current.paid)
            throw QString("Change at least one payment field.");
        appendVersion(original.id, current.revision + 1, data, reason);
        run("INSERT INTO payment_dates(payment,revision,paid) VALUES(?,?,?)",
            {original.id, current.revision + 1, paid});
        Audit::append("Corrected payment", "Payment", original.id,
                      QString("Revision %1, %2 to %3 cents, %4 to %5")
                          .arg(current.revision + 1)
                          .arg(d.cents)
                          .arg(data.cents)
                          .arg(current.paid, paid));
    });
}
