#pragma once
#include <QWidget>
#include <functional>
class QComboBox;
class QLineEdit;
class QTableView;

class ColumnFilter final : public QWidget
{
  public:
    ColumnFilter(QTableView *table, std::function<void()> changed);
    bool active() const;
    bool matches(const QString &cell) const;
    int column() const;
    void clear();
    void useCell(const QModelIndex &index);

  private:
    void apply(const QString &value, bool empty);
    QComboBox *field;
    QLineEdit *value;
    QString needle;
    bool matchEmpty = false;
    std::function<void()> changed;
};
