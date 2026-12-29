#pragma once
#include <QDate>
#include <QList>
class QWidget;

struct MonthlyPayments
{
    QString month;
    qint64 count;
    qint64 cents;
};
struct PaymentReport
{
    QDate from, to;
    QList<MonthlyPayments> months;
    qint64 count = 0, cents = 0;
    QByteArray csv() const;
};
PaymentReport paymentReport(QDate from, QDate to);
void showPaymentReport(QWidget *parent);
