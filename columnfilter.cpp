#include "columnfilter.h"
#include <QtWidgets>

ColumnFilter::ColumnFilter(QTableView *table, std::function<void()> callback)
    : field(new QComboBox), value(new QLineEdit), changed(std::move(callback))
{
    auto row = new QHBoxLayout(this);
    row->setContentsMargins(0, 0, 0, 0);
    field->setObjectName("filterColumn");
    field->setAccessibleName("Exact match column");
    field->setMinimumWidth(140);
    for (int col = 0; col < table->model()->columnCount(); ++col)
        field->addItem(table->model()->headerData(col, Qt::Horizontal).toString());
    value->setObjectName("exactValue");
    value->setAccessibleName("Exact value");
    value->setPlaceholderText("Exact value");
    value->setMinimumWidth(130);
    value->setClearButtonEnabled(true);
    value->setToolTip("Match the complete value. Right-click a cell to copy its value here.");
    value->setMaxLength(1000000);
    auto label = new QLabel("Match");
    label->setBuddy(field);
    row->addWidget(label);
    row->addWidget(field);
    row->addWidget(value, 1);
    connect(field, &QComboBox::currentIndexChanged, this, [this] {
        clear();
        value->setFocus();
    });
    connect(value, &QLineEdit::textChanged, this, [this](const QString &text) { apply(text, false); });
    connect(value, &QLineEdit::returnPressed, this, [this, table] {
        if (!active() || column() != 0)
            return;
        for (int i = 0; i < table->model()->rowCount(); ++i)
            if (!table->isRowHidden(i))
            {
                table->selectRow(i);
                table->scrollTo(table->model()->index(i, 0));
                table->setFocus();
                break;
            }
    });
    table->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(table, &QTableView::customContextMenuRequested, this, [this, table](QPoint point) {
        QPersistentModelIndex index = table->indexAt(point);
        if (!index.isValid())
            return;
        QMenu menu(table);
        auto match = menu.addAction("Match this cell");
        auto reset = menu.addAction("Clear exact match");
        reset->setEnabled(active());
        auto chosen = menu.exec(table->viewport()->mapToGlobal(point));
        if (chosen == match)
            useCell(index);
        else if (chosen == reset)
            clear();
    });
}

void ColumnFilter::useCell(const QModelIndex &index)
{
    if (!index.isValid())
        return;
    const auto text = index.data().toString();
    QSignalBlocker blockField(field), blockValue(value);
    field->setCurrentIndex(index.column());
    value->setText(text.isEmpty() ? QString("(empty)") : text);
    apply(text, text.isEmpty());
}

void ColumnFilter::apply(const QString &text, bool empty)
{
    needle = text;
    matchEmpty = empty;
    changed();
}

bool ColumnFilter::active() const
{
    return matchEmpty || !needle.isEmpty();
}
int ColumnFilter::column() const
{
    return field->currentIndex();
}
bool ColumnFilter::matches(const QString &cell) const
{
    return !active() || cell.compare(needle, Qt::CaseInsensitive) == 0;
}

void ColumnFilter::clear()
{
    value->clear();
}
