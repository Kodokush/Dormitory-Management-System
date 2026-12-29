#pragma once
#include <QWidget>
class DirectoryService;
class Dashboard;
class RentPage;
class TablePage;
class QLineEdit;
class QStackedWidget;
class QVBoxLayout;

class MainWindow final : public QWidget
{
  public:
    MainWindow(bool demo, DirectoryService &service);

  private:
    void resetFilters();
    void refresh();
    void reloadAfterSave();
    void finishEdit(int result);
    void addBackupActions(QVBoxLayout *menu);
    DirectoryService &directoryService;
    Dashboard *dashboard;
    RentPage *rent;
    QList<TablePage *> pages;
    QLineEdit *search;
    QStackedWidget *tabs;
};
bool confirmRestore(QWidget *parent, const QString &path);
