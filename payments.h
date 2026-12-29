#pragma once
#include <QStringList>

struct PaymentDetails
{
    qint64 cents;
    QString method = "Unspecified", purpose = "Unspecified", period = "";
};
struct PaymentSnapshot
{
    int id, resident, revision;
    QString name, paid;
    PaymentDetails details;
    QStringList history;
};
void recordPayment(int resident, int cents);
void recordPayment(int resident, PaymentDetails details, int staffId = 0);
PaymentSnapshot loadPayment(int id);
void correctPayment(const PaymentSnapshot &original, PaymentDetails details, QString reason, QString paid = {});
