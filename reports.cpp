#include "access.h"
#include "reports.h"
#include "printing.h"
#include "storage.h"
#include <QtSql>
#include <QtWidgets>

static QString euros(qint64 cents)
{
    return QString("%1.%2").arg(cents / 100).arg(cents % 100, 2, 10, QChar('0'));
}

PaymentReport paymentReport(QDate from, QDate to)
{
    Access::require(Access::Role::Accountant);
    if (!from.isValid() || !to.isValid() || from > to)
        throw QString("The start date must be on or before the end date.");
    PaymentReport report{from, to, {}};
    auto query = run("SELECT substr(paid,1,7), count(*),sum(cents) FROM current_payments WHERE paid BETWEEN ? AND ? "
                     "GROUP BY 1 ORDER BY 1",
                     {from.toString(Qt::ISODate), to.toString(Qt::ISODate)});
    while (query.next())
    {
        MonthlyPayments month{query.value(0).toString(), query.value(1).toLongLong(), query.value(2).toLongLong()};
        if (month.cents > std::numeric_limits<qint64>::max() - report.cents)
            throw QString("Total too large. Choose a shorter period.");
        report.months.append(month);
        report.count += month.count;
        report.cents += month.cents;
    }
    if (query.lastError().isValid())
        throw query.lastError().text();
    return report;
}

QByteArray PaymentReport::csv() const
{
    QByteArray data = "From,To,Month,Payments,Amount (EUR)\r\n";
    for (const auto &row : months)
    {
        data += QString("%1,%2,%3,%4,%5\r\n")
                    .arg(from.toString(Qt::ISODate), to.toString(Qt::ISODate), row.month)
                    .arg(row.count)
                    .arg(euros(row.cents))
                    .toUtf8();
    }
    return data;
}

void showPaymentReport(QWidget *parent)
{
    QDialog dialog(parent);
    dialog.setWindowTitle("Payment report");
    dialog.resize(780, 480);
    auto layout = new QVBoxLayout(&dialog);
    layout->setContentsMargins(22, 22, 22, 22);
    layout->setSpacing(14);
    auto period = new QHBoxLayout;
    layout->addLayout(period);
    auto today = QDate::currentDate();
    auto from = new QDateEdit(QDate(today.year(), 1, 1));
    auto to = new QDateEdit(today);
    for (auto field : {from, to})
    {
        auto title = field == from ? "From" : "To";
        period->addWidget(new QLabel(title));
        field->setAccessibleName(title);
        field->setDisplayFormat("yyyy-MM-dd");
        field->setButtonSymbols(QAbstractSpinBox::NoButtons);
        field->setMinimumWidth(126);
        period->addWidget(field);
    }
    auto month = new QPushButton("This month");
    auto year = new QPushButton("This year");
    period->addWidget(month);
    period->addWidget(year);
    auto summary = new QLabel;
    summary->setObjectName("section");
    layout->addWidget(summary);
    auto rows = new QTableWidget(0, 4);
    rows->setHorizontalHeaderLabels({"Month", "Payments", "Amount (EUR)", "Share of total"});
    rows->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    rows->verticalHeader()->hide();
    rows->verticalHeader()->setDefaultSectionSize(44);
    rows->setEditTriggers(QAbstractItemView::NoEditTriggers);
    rows->setSelectionMode(QAbstractItemView::NoSelection);
    rows->setShowGrid(false);
    layout->addWidget(rows);
    auto footer = new QHBoxLayout;
    layout->addLayout(footer);
    footer->addWidget(new QLabel("All residents  /  Both dates included"), 1);
    auto print = new QPushButton("Print / PDF");
    footer->addWidget(print);
    auto save = new QPushButton("Export CSV");
    save->setObjectName("primary");
    footer->addWidget(save);
    auto close = new QPushButton("Close");
    footer->addWidget(close);
    QObject::connect(close, &QPushButton::clicked, &dialog, &QDialog::accept);
    PaymentReport report;
    auto refresh = [&] {
        rows->setRowCount(0);
        save->setEnabled(false);
        print->setEnabled(false);
        try
        {
            report = paymentReport(from->date(), to->date());
            summary->setText(report.count
                                 ? QString("EUR %1    /    %2 payments").arg(euros(report.cents)).arg(report.count)
                                 : "No payments in this period.");
            for (const auto &entry : report.months)
            {
                int i = rows->rowCount();
                rows->insertRow(i);
                rows->setItem(i, 0, new QTableWidgetItem(entry.month));
                rows->setItem(i, 1, new QTableWidgetItem(QString::number(entry.count)));
                rows->setItem(i, 2, new QTableWidgetItem(euros(entry.cents)));
                auto bar = new QProgressBar;
                bar->setValue(qRound(100.0 * entry.cents / report.cents));
                bar->setTextVisible(false);
                auto cell = new QWidget;
                auto line = new QHBoxLayout(cell);
                line->addWidget(bar, 1);
                line->addWidget(new QLabel(QString::number(bar->value()) + "%"));
                rows->setCellWidget(i, 3, cell);
            }
            save->setEnabled(report.count > 0);
            print->setEnabled(report.count > 0);
        }
        catch (const QString &error)
        {
            summary->setText(error);
        }
    };
    for (auto field : {from, to})
        QObject::connect(field, &QDateEdit::dateChanged, &dialog, refresh);
    for (auto preset : {month, year})
        QObject::connect(preset, &QPushButton::clicked, &dialog, [=] {
            from->setDate(QDate(today.year(), preset == month ? today.month() : 1, 1));
            to->setDate(today);
        });
    QObject::connect(print, &QPushButton::clicked, &dialog, [&] {
        auto subtitle = QString("%1 to %2    /    %3")
                            .arg(report.from.toString(Qt::ISODate), report.to.toString(Qt::ISODate), summary->text());
        auto printable = PrintTable::snapshot(*rows->model(), "Payment report", subtitle);
        for (int i = 0; i < report.months.size(); ++i)
            printable.rows[i][3] = QString::number(qRound(100.0 * report.months[i].cents / report.cents)) + "%";
        printable.preview(&dialog);
    });
    QObject::connect(save, &QPushButton::clicked, &dialog, [&] {
        auto path = QFileDialog::getSaveFileName(&dialog, "Export monthly totals", "payments.csv", "CSV files (*.csv)");
        if (path.isEmpty())
            return;
        QSaveFile file(path);
        auto data = report.csv();
        if (!file.open(QIODevice::WriteOnly) || file.write(data) != data.size() || !file.commit())
            QMessageBox::warning(&dialog, "Export failed", file.errorString());
    });
    refresh();
    dialog.exec();
}
