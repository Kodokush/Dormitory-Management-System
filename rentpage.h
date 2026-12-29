#pragma once
#include <QWidget>
class QDateEdit;
class QTableWidget;
class QLabel;
class ColumnFilter;
class RentPage final : public QWidget
{
  public:
    RentPage();
    void refresh();
    void reload();
    void selectCurrentMonth();
    void filter(const QString &text);
    void print();

  private:
    void editRates(bool personal);

    QDateEdit *month;
    QTableWidget *table;
    ColumnFilter *exact;
    QLabel *totals;
    QLabel *details;
};
