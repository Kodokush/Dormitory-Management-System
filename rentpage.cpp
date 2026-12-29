#include "rentpage.h"
#include "columnfilter.h"
#include "forms.h"
#include "printing.h"
#include "rent.h"
#include "storage.h"
#include <QtWidgets>
#include <cmath>

namespace
{
class BalanceItem final : public QTableWidgetItem
{
  public:
    using QTableWidgetItem::QTableWidgetItem;
    bool operator<(const QTableWidgetItem &other) const override
    {
        if (column() == 0 || (column() >= 2 && column() <= 4))
        {
            if (text() == "N/A" || other.text() == "N/A")
                return other.text() == "N/A" && text() != "N/A";
            return text().remove('.').toLongLong() < other.text().remove('.').toLongLong();
        }
        return text().compare(other.text(), Qt::CaseInsensitive) < 0;
    }
};

QDateEdit *monthField(QDate date)
{
    auto field = new QDateEdit(date);
    field->setButtonSymbols(QAbstractSpinBox::NoButtons);
    field->setAlignment(Qt::AlignCenter);
    field->setDisplayFormat("MMMM yyyy");
    field->setLocale(QLocale(QLocale::English));
    field->setMinimumWidth(178);
    field->setDateRange(QDate(1900, 1, 1), QDate(9998, 12, 31));
    field->setAccessibleName("Billing month");
    return field;
}
QHBoxLayout *monthControls(QDateEdit *field)
{
    auto row = new QHBoxLayout;
    auto back = new QPushButton("Previous");
    auto next = new QPushButton("Next");
    for (auto button : {back, next})
        button->setAutoDefault(false);
    row->addWidget(back);
    row->addWidget(field, 1);
    row->addWidget(next);
    QObject::connect(back, &QPushButton::clicked, field, [field] { field->setDate(field->date().addMonths(-1)); });
    QObject::connect(next, &QPushButton::clicked, field, [field] { field->setDate(field->date().addMonths(1)); });
    return row;
}
} // namespace

RentPage::RentPage()
{
    auto layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(12);
    auto bar = new QHBoxLayout;
    layout->addLayout(bar);
    month = monthField(QDate::currentDate());
    bar->addLayout(monthControls(month));
    bar->addStretch();
    auto rooms = new QPushButton("Room rates");
    auto people = new QPushButton("Personal rates");
    rooms->setObjectName("primary");
    bar->addWidget(rooms);
    bar->addWidget(people);
    totals = new QLabel;
    totals->setObjectName("section");
    totals->setWordWrap(true);
    layout->addWidget(totals);
    auto note = new QLabel("Open stays are projected to month end. Only Rent payments assigned to this month count.");
    note->setWordWrap(true);
    layout->addWidget(note);
    table = new QTableWidget(0, 6);
    table->setHorizontalHeaderLabels({"ID", "Resident", "Due (EUR)", "Paid (EUR)", "Balance (EUR)", "Status"});
    table->setSelectionBehavior(QAbstractItemView::SelectRows);
    table->setSelectionMode(QAbstractItemView::SingleSelection);
    table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    table->setAlternatingRowColors(true);
    table->setShowGrid(false);
    table->verticalHeader()->hide();
    table->verticalHeader()->setDefaultSectionSize(44);
    table->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    table->horizontalHeader()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
    table->horizontalHeader()->setMinimumSectionSize(52);
    exact = new ColumnFilter(table, [this] { filter(property("search").toString()); });
    layout->addWidget(exact);
    layout->addWidget(table, 1);
    table->horizontalHeader()->setSortIndicator(1, Qt::AscendingOrder);
    connect(table->model(), &QAbstractItemModel::layoutChanged, this, [this] {
        if (table->isSortingEnabled())
            filter(property("search").toString());
    });
    details = new QLabel;
    details->setTextFormat(Qt::PlainText);
    details->setWordWrap(true);
    layout->addWidget(details);
    connect(table, &QTableWidget::itemSelectionChanged, this, [this] {
        auto selected = table->selectionModel()->selectedRows();
        if (!selected.isEmpty())
            details->setText(selected.first().data(Qt::UserRole).toString());
    });
    connect(month, &QDateEdit::dateChanged, this, [this] { reload(); });
    for (auto button : {rooms, people})
        connect(button, &QPushButton::clicked, this, [=] {
            try
            {
                editRates(button == people);
            }
            catch (const QString &error)
            {
                QMessageBox::warning(this, "Cannot load rates", error);
            }
        });
}

void RentPage::selectCurrentMonth()
{
    exact->clear();
    QSignalBlocker blocker(month);
    month->setDate(QDate::currentDate());
}

void RentPage::reload()
{
    try
    {
        refresh();
    }
    catch (const QString &error)
    {
        QMessageBox::warning(this, "Cannot load balances", error);
    }
}

void RentPage::refresh()
{
    table->setSortingEnabled(false);
    table->setRowCount(0);
    totals->clear();
    details->clear();
    auto rows = rentBalances(month->date());
    for (const auto &row : rows)
    {
        int i = table->rowCount();
        table->insertRow(i);
        auto balance = row.balance().value_or(0);
        QStringList cells{QString::number(row.id),
                          row.resident,
                          row.charge ? rentEuros(*row.charge) : "N/A",
                          rentEuros(row.paid),
                          row.charge ? rentEuros(balance) : "N/A",
                          row.status};
        for (int col = 0; col < cells.size(); ++col)
        {
            auto item = new BalanceItem(cells.at(col));
            if (col >= 2 && col <= 4)
                item->setTextAlignment(Qt::AlignRight | Qt::AlignVCenter);
            if (col == 5)
                item->setTextAlignment(Qt::AlignCenter);
            table->setItem(i, col, item);
        }
        auto first = table->item(i, 0);
        first->setData(Qt::UserRole, row.breakdown.isEmpty()
                                         ? QString("Payment without a matching stay. Review the billing month.")
                                         : row.breakdown.join("     |     "));
        if (row.charge)
            first->setData(Qt::UserRole + 1, balance);
        table->item(i, 5)->setForeground(QColor(!row.charge || balance < 0 ? "#a24418"
                                                : balance > 0              ? "#215f9c"
                                                                           : "#10665f"));
    }
    table->setSortingEnabled(true);
    filter(property("search").toString());
}

void RentPage::filter(const QString &text)
{
    setProperty("search", text);
    table->clearSelection();
    qint64 due = 0, credit = 0;
    int count = 0, unknown = 0;
    for (int r = 0; r < table->rowCount(); ++r)
    {
        bool match = text.isEmpty();
        for (int c = 0; c < table->columnCount(); ++c)
            match |= table->item(r, c)->text().contains(text, Qt::CaseInsensitive);
        match &= exact->matches(table->item(r, exact->column())->text());
        table->setRowHidden(r, !match);
        if (!match)
            continue;
        ++count;
        auto value = table->item(r, 0)->data(Qt::UserRole + 1);
        if (!value.isValid())
            ++unknown;
        else if (value.toLongLong() < 0)
            due -= value.toLongLong();
        else
            credit += value.toLongLong();
    }
    totals->setText(
        QString("Residents: %1     /     Outstanding: EUR %2     /     Credit: EUR %3     /     Needs review: %4")
            .arg(count)
            .arg(rentEuros(due), rentEuros(credit))
            .arg(unknown));
    details->setText(count ? "Select a resident to see nights and rates. A negative balance is outstanding."
                     : table->rowCount() ? "No matches. Try another search."
                                         : "No stays or assigned rent payments for this month.");
}

void RentPage::print()
{
    auto report =
        PrintTable::snapshot(*table->model(), "Rent balances",
                             month->date().toString("yyyy-MM") + "    /    Open stays projected to month end");
    if (exact->active() || !property("search").toString().isEmpty())
        report.subtitle += "    /    Filtered results";
    for (int i = report.rows.size() - 1; i >= 0; --i)
        if (table->isRowHidden(i))
            report.rows.removeAt(i);
    if (report.rows.isEmpty())
        QMessageBox::information(this, "Print preview", "No balances to print.");
    else
        report.preview(this);
}

void RentPage::editRates(bool personal)
{
    QDialog dialog(this);
    dialog.setWindowTitle(personal ? "Personal rates" : "Room rates");
    QFormLayout form(&dialog);
    form.setContentsMargins(22, 22, 22, 22);
    form.setSpacing(14);
    QComboBox target;
    auto q = run(personal ? "SELECT id,name FROM active_residents ORDER BY name,id"
                          : "SELECT id,number FROM active_rooms ORDER BY number");
    while (q.next())
        target.addItem(QString("%1 (#%2)").arg(q.value(1).toString(), q.value(0).toString()), q.value(0));
    if (!target.count())
        throw QString(personal ? "Add a resident first." : "Add a room first.");
    target.setPlaceholderText(personal ? "Select a resident" : "Select a room");
    target.setCurrentIndex(-1);
    form.addRow(personal ? "Resident" : "Room", &target);
    auto effective = monthField(month->date());
    form.addRow("Effective from", monthControls(effective));
    QDoubleSpinBox amount;
    amount.setRange(0, 1000000);
    amount.setAccessibleName("Monthly rate per resident in euros");
    auto controls = new QWidget;
    auto steps = numberControls(amount, true);
    steps->setContentsMargins(0, 0, 0, 0);
    controls->setLayout(steps);
    form.addRow("Monthly rate (EUR)", controls);
    QCheckBox inherit("Use room rate from this month");
    if (personal)
        form.addRow(&inherit);
    auto note = new QLabel(
        "Per resident, per month. Changes recalculate balances from this month until the next scheduled rate.");
    note->setWordWrap(true);
    form.addRow(note);
    auto history = new QPlainTextEdit;
    history->setReadOnly(true);
    history->setMinimumWidth(460);
    history->setPlaceholderText("No rate history");
    form.addRow("Rate history", history);
    QDialogButtonBox buttons(QDialogButtonBox::Cancel);
    auto submit = buttons.addButton("Save rate", QDialogButtonBox::AcceptRole);
    submit->setObjectName("primary");
    submit->setEnabled(false);
    form.addRow(&buttons);
    std::optional<RateHistory> original;
    connect(&target, &QComboBox::currentIndexChanged, &dialog, [&] {
        original.reset();
        history->clear();
        submit->setEnabled(false);
        amount.setValue(0);
        inherit.setChecked(false);
        try
        {
            original = rateHistory(personal, target.currentData().toInt());
            history->setPlainText(original->entries.join("\n"));
            submit->setEnabled(true);
        }
        catch (const QString &error)
        {
            QMessageBox::warning(&dialog, "Cannot load rates", error);
        }
    });
    connect(&inherit, &QCheckBox::toggled, controls, &QWidget::setDisabled);
    connect(&buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    connect(&buttons, &QDialogButtonBox::accepted, &dialog, [&] {
        if (!original)
            return;
        try
        {
            std::optional<qint64> cents;
            if (!inherit.isChecked())
            {
                cents = std::llround(amount.value() * 100);
                if (*cents == 0 &&
                    QMessageBox::question(&dialog, "Zero rent", "Save a monthly rate of EUR 0.00?",
                                          QMessageBox::Yes | QMessageBox::No, QMessageBox::No) != QMessageBox::Yes)
                    return;
            }
            saveRate(*original, effective->date(), cents);
            dialog.accept();
        }
        catch (const QString &error)
        {
            QMessageBox::warning(&dialog, "Cannot save rate", error);
        }
    });
    if (dialog.exec() == QDialog::Accepted)
        reload();
}
