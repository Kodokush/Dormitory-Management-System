#pragma once
class QWidget;
class QDialog;
class QComboBox;
void populateResponsibleStaff(QComboBox &box);
void showEditConflict(QDialog &editor);
constexpr int RefreshRequested = 2;
enum class Operation
{
    CheckIn,
    CheckOut
};
bool showStayDates(QWidget *parent, int id);
bool showPayment(QWidget *parent, int id = 0);
bool showForm(QWidget *parent, Operation operation);
int editStaff(QWidget *parent, int id = 0);
class QAbstractSpinBox;
class QHBoxLayout;
QHBoxLayout *numberControls(QAbstractSpinBox &field, bool money);
int editIncident(QWidget *parent, int id = 0);
enum class EntryType
{
    Room,
    Resident
};
class QModelIndex;
class DirectoryService;
int editEntry(QWidget *parent, DirectoryService &service, EntryType type, const QModelIndex &index);
