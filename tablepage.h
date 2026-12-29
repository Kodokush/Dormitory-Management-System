#pragma once
#include <QWidget>
class QSqlQueryModel;
class RecordProxy;
class ColumnFilter;
class QTableView;
class QLabel;
class QComboBox;

enum Section
{
    Rooms,
    Residents,
    Stays,
    Payments,
    Staff,
    Incidents,
    Overview,
    Rent
};

struct TableDefinition
{
    Section section;
    QString title;
    QString emptyMessage;
    QString query;
};

const QList<TableDefinition> &tableDefinitions();

class TablePage final : public QWidget
{
  public:
    explicit TablePage(const TableDefinition &definition, QWidget *parent = nullptr);
    void refresh();
    QString reportSubtitle() const;
    void resetScope();
    void setFilter(const QString &text);
    QTableView *table() const
    {
        return view;
    }

  private:
    void updateVisibility();
    void loadRows();
    QComboBox *scope = nullptr;
    QLabel *count = nullptr;
    void configureIncidents();
    TableDefinition definition;
    QTableView *view;
    QLabel *empty;
    QSqlQueryModel *model;
    RecordProxy *proxy;
    ColumnFilter *exact = nullptr;
};
