#include "tablepage.h"
#include "access.h"
#include "activityqueries.h"
#include "columnfilter.h"
#include "directoryrepository.h"
#include "storage.h"
#include <QtSql>
#include <QtWidgets>

class RecordProxy final : public QSortFilterProxyModel
{
    Section section;

  public:
    ColumnFilter *exact = nullptr;
    RecordProxy(Section section, QObject *parent) : QSortFilterProxyModel(parent), section(section)
    {
    }
    void refilter()
    {
        invalidateFilter();
    }

  protected:
    bool filterAcceptsRow(int row, const QModelIndex &parent) const override
    {
        if (exact && exact->active() &&
            !exact->matches(sourceModel()->index(row, exact->column(), parent).data().toString()))
            return false;
        return QSortFilterProxyModel::filterAcceptsRow(row, parent);
    }
    bool lessThan(const QModelIndex &left, const QModelIndex &right) const override
    {
        // The payment query formats cents as fixed-point text for display and printing.
        if (section == Payments && left.column() == 4)
        {
            auto cents = [](const QModelIndex &i) { return i.data().toString().remove('.').toLongLong(); };
            return cents(left) < cents(right);
        }
        return QSortFilterProxyModel::lessThan(left, right);
    }
};

// Use the same plain-text layout for measurement and painting, including unbroken words.
class DetailsDelegate final : public QStyledItemDelegate
{
    QTableView *table;
    void layout(QTextDocument &doc, const QModelIndex &index, const QFont &font) const
    {
        doc.setDocumentMargin(7);
        doc.setDefaultFont(font);
        QTextOption option;
        option.setWrapMode(QTextOption::WrapAtWordBoundaryOrAnywhere);
        doc.setDefaultTextOption(option);
        doc.setPlainText(index.data().toString());
        doc.setTextWidth(qMax(20, table->columnWidth(index.column()) - 2));
    }

  public:
    explicit DetailsDelegate(QTableView *view) : QStyledItemDelegate(view), table(view)
    {
    }
    QSize sizeHint(const QStyleOptionViewItem &option, const QModelIndex &index) const override
    {
        QTextDocument doc;
        layout(doc, index, option.font);
        return {200, qMax(42, qCeil(doc.size().height()) + 2)};
    }
    void paint(QPainter *p, const QStyleOptionViewItem &option, const QModelIndex &index) const override
    {
        QStyleOptionViewItem background(option);
        initStyleOption(&background, index);
        background.text.clear();
        table->style()->drawControl(QStyle::CE_ItemViewItem, &background, p, table);
        QTextDocument doc;
        layout(doc, index, option.font);
        p->save();
        p->setClipRect(option.rect);
        p->translate(option.rect.left(), option.rect.top() + (option.rect.height() - doc.size().height()) / 2);
        QAbstractTextDocumentLayout::PaintContext context;
        context.palette = option.palette;
        if (option.state & QStyle::State_Selected)
            context.palette.setColor(QPalette::Text, option.palette.highlightedText().color());
        doc.documentLayout()->draw(p, context);
        p->restore();
    }
};

const QList<TableDefinition> &tableDefinitions()
{
    static const QList<TableDefinition> definitions = {
        {Rooms, "Rooms", "No rooms yet. Add a room to start.", SqlDirectoryRepository::roomsQuery()},
        {Residents, "Residents", "No residents yet. Add a resident to start.",
         SqlDirectoryRepository::residentsQuery()},
        {Stays, "Stays", "No stays yet. Check in a resident to start.", ActivityQueries::stays()},
        {Payments, "Payments", "No payments yet. Record a payment to start.",
         "SELECT p.id AS ID,paid AS Date, resident AS 'Resident ID', residents.name AS Resident, "
         "printf('%.2f',cents/100.0) AS 'Amount (EUR)',method AS Method,purpose AS Purpose,"
         "period AS 'For month',revision AS Corrections, coalesce(worker.name,'Unassigned') AS 'Responsible staff' "
         "FROM current_payments p "
         "LEFT JOIN assignments a ON a.payment=p.id LEFT JOIN staff worker ON worker.id=a.staff_id "
         "JOIN residents ON residents.id=resident ORDER BY paid DESC,p.id DESC"},
        {Staff, "Staff", "No staff yet. Add a staff member to start.",
         "SELECT s.id AS ID,s.name AS Name,p.title AS Position,s.phone AS Phone,s.email AS Email FROM active_staff s "
         "JOIN positions p ON p.id=s.position_id ORDER BY s.name,s.id"},
        {Incidents, "Incidents", "No incidents yet. Report an incident to start.", ActivityQueries::incidents()}};
    return definitions;
}

TablePage::TablePage(const TableDefinition &spec, QWidget *parent)
    : QWidget(parent), definition(spec), view(new QTableView(this)), empty(new QLabel(this)),
      model(new QSqlQueryModel(view)), proxy(new RecordProxy(spec.section, view))
{
    proxy->setSourceModel(model);
    proxy->setSortCaseSensitivity(Qt::CaseInsensitive);
    proxy->setFilterKeyColumn(-1);
    proxy->setFilterCaseSensitivity(Qt::CaseInsensitive);
    view->setModel(proxy);
    view->setShowGrid(false);
    view->verticalHeader()->setDefaultSectionSize(42);
    view->setSelectionMode(QAbstractItemView::SingleSelection);
    view->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    view->setAlternatingRowColors(true);
    view->verticalHeader()->hide();
    view->setSelectionBehavior(QAbstractItemView::SelectRows);
    auto column = new QVBoxLayout(this);
    column->setContentsMargins(0, 8, 0, 0);
    empty->setAlignment(Qt::AlignCenter);
    auto controls = new QHBoxLayout;
    column->addLayout(controls);
    if (spec.section == Stays || spec.section == Incidents)
    {
        scope = new QComboBox;
        scope->setObjectName("scope");
        scope->setMinimumWidth(210);
        scope->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
        scope->setAccessibleName(spec.section == Stays ? "Stay status" : "Resident");
        if (spec.section == Stays)
        {
            scope->addItem("All stays", ActivityQueries::All);
            scope->addItem("Active stays", ActivityQueries::Active);
            scope->addItem("Completed stays", ActivityQueries::Completed);
        }
        controls->addWidget(new QLabel(scope->accessibleName()));
        controls->addWidget(scope);
        connect(scope, &QComboBox::currentIndexChanged, this, [this] {
            try
            {
                loadRows();
            }
            catch (const QString &error)
            {
                model->clear();
                updateVisibility();
                QMessageBox::warning(this, "Filter failed", error);
            }
        });
    }
    column->addWidget(empty);
    column->addWidget(view);
    refresh();
    exact = new ColumnFilter(view, [this] {
        proxy->refilter();
        updateVisibility();
    });
    proxy->exact = exact;
    controls->addWidget(exact, 1);
    count = new QLabel;
    count->setObjectName("recordCount");
    controls->addWidget(count);
    updateVisibility();
    view->horizontalHeader()->setSortIndicator(-1, Qt::AscendingOrder);
    view->setSortingEnabled(true);
    // Per-column settings require an initialized SQL model.
    if (spec.section == Incidents)
        configureIncidents();
    if (spec.section == Stays)
    {
        view->horizontalHeader()->setMinimumSectionSize(78);
        for (int c : {0, 2, 3, 4, 5, 6})
            view->horizontalHeader()->setSectionResizeMode(c, QHeaderView::ResizeToContents);
        view->sortByColumn(0, Qt::DescendingOrder);
    }
    if (spec.section == Payments)
    {
        view->horizontalHeader()->setMinimumSectionSize(54);
        for (int c : {0, 1, 2, 4, 5, 6, 7, 8})
            view->horizontalHeader()->setSectionResizeMode(c, QHeaderView::ResizeToContents);
    }
    if (spec.section == Stays || spec.section == Payments)
    {
        int resident = spec.section == Stays ? 1 : 3;
        view->horizontalHeader()->setSectionResizeMode(resident, QHeaderView::Interactive);
        view->setColumnWidth(resident, 150);
        int last = model->columnCount() - 1;
        view->horizontalHeader()->setSectionResizeMode(last, QHeaderView::Interactive);
        view->setColumnWidth(last, 175);
    }
    if (spec.section == Staff)
    {
        view->horizontalHeader()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
        view->sortByColumn(1, Qt::AscendingOrder);
    }
}

void TablePage::refresh()
{
    if (definition.section == Incidents)
    {
        QSignalBlocker blocker(scope);
        auto selected = scope->currentData();
        auto q = run(ActivityQueries::residents());
        scope->clear();
        scope->addItem("All residents");
        while (q.next())
            scope->addItem(QString("%1 (#%2)").arg(q.value(1).toString(), q.value(0).toString()), q.value(0));
        if (q.lastError().isValid())
            throw q.lastError().text();
        scope->setCurrentIndex(qMax(0, scope->findData(selected)));
    }
    loadRows();
}

void TablePage::resetScope()
{
    exact->clear();
    if (scope)
        scope->setCurrentIndex(0);
}

QString TablePage::reportSubtitle() const
{
    QString label = scope ? scope->currentText() : "All records";
    if (definition.section == Incidents && scope->currentIndex() > 0)
        label = QString("Resident #%1").arg(scope->currentData().toString());
    if (exact->active())
        label += "   /   Exact match on " + model->headerData(exact->column(), Qt::Horizontal).toString();
    if (!proxy->filterRegularExpression().pattern().isEmpty())
        label += "   /   Filtered results";
    return QString("%1 records   /   %2").arg(proxy->rowCount()).arg(label);
}

void TablePage::loadRows()
{
    using Access::Role;
    Access::require(definition.section == Payments    ? Role::Accountant
                    : definition.section == Rooms     ? Role::Technician
                    : definition.section == Incidents ? Role::Security
                                                      : Role::Administrator);
    if (scope)
        model->setQuery(run(definition.query, {scope->currentData()}));
    else
        model->setQuery(definition.query);
    while (model->canFetchMore())
        model->fetchMore();
    if (model->lastError().isValid())
        throw model->lastError().text();
    updateVisibility();
}

void TablePage::setFilter(const QString &text)
{
    proxy->setFilterFixedString(text);
    updateVisibility();
}

void TablePage::updateVisibility()
{
    bool missing = proxy->rowCount() == 0;
    if (count)
        count->setText(QString("Showing %1 of %2").arg(proxy->rowCount()).arg(model->rowCount()));
    QString reason = definition.emptyMessage;
    if (model->rowCount() > 0)
        reason = exact && exact->active() ? "No matches. Check the exact value and search text."
                                          : "No matches. Try a different search.";
    else if (scope && scope->currentIndex() > 0)
        reason = definition.section == Stays ? "No stays with this status." : "No incidents for this resident.";
    empty->setText(reason);
    empty->setVisible(missing);
    view->setVisible(!missing);
}

void TablePage::configureIncidents()
{
    auto incidents = view;
    constexpr int detailsColumn = 6;
    incidents->setItemDelegateForColumn(detailsColumn, new DetailsDelegate(incidents));
    incidents->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    incidents->setTextElideMode(Qt::ElideNone);
    auto headerRow = incidents->horizontalHeader();
    for (int col : {0, 1, 3, 5})
        headerRow->setSectionResizeMode(col, QHeaderView::ResizeToContents);
    for (int col : {2, 4})
    {
        headerRow->setSectionResizeMode(col, QHeaderView::Fixed);
        headerRow->resizeSection(col, 135);
    }
    incidents->verticalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    QObject::connect(headerRow, &QHeaderView::sectionResized, incidents, [incidents](int col, int, int) {
        if (col == detailsColumn)
            incidents->resizeRowsToContents();
    });
    incidents->resizeRowsToContents();
}
