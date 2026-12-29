#include "views.h"
#include "access.h"
#include "accountui.h"
#include "archiveui.h"
#include "audit.h"
#include "backup.h"
#include "dashboard.h"
#include "forms.h"
#include "help.h"
#include "printing.h"
#include "profiledialog.h"
#include "rentpage.h"
#include "reports.h"
#include "storage.h"
#include "tablepage.h"
#include <QSqlError>
#include <QSqlQueryModel>
#include <QtWidgets>

static void showAuditLog(QWidget *parent)
{
    QDialog dialog(parent);
    dialog.setWindowTitle("Activity log");
    dialog.resize(1080, 570);
    QVBoxLayout layout(&dialog);
    layout.setContentsMargins(22, 20, 22, 20);
    layout.setSpacing(12);
    auto heading = new QLabel("Activity log");
    heading->setObjectName("heading");
    layout.addWidget(heading);
    layout.addWidget(
        new QLabel("Operator is the signed-in account. Responsible staff is the employee assigned to the operation."));
    QLineEdit search;
    search.setPlaceholderText("Search by date, operator, role, action or record");
    search.setClearButtonEnabled(true);
    layout.addWidget(&search);
    QSqlQueryModel model;
    model.setQuery(Audit::events());
    while (model.canFetchMore())
        model.fetchMore();
    if (model.lastError().isValid())
        throw model.lastError().text();
    QSortFilterProxyModel filter;
    filter.setSourceModel(&model);
    filter.setFilterKeyColumn(-1);
    filter.setFilterCaseSensitivity(Qt::CaseInsensitive);
    QTableView table;
    table.setModel(&filter);
    table.setEditTriggers(QAbstractItemView::NoEditTriggers);
    table.setSelectionBehavior(QAbstractItemView::SelectRows);
    table.setAlternatingRowColors(true);
    table.setShowGrid(false);
    table.verticalHeader()->hide();
    table.verticalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    table.horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    table.horizontalHeader()->setSectionResizeMode(6, QHeaderView::Stretch);
    table.setTextElideMode(Qt::ElideNone);
    layout.addWidget(&table, 1);
    auto count = new QLabel;
    auto update = [&] {
        filter.setFilterFixedString(search.text());
        count->setText(QString("Showing %1 of %2 events").arg(filter.rowCount()).arg(model.rowCount()));
    };
    QObject::connect(&search, &QLineEdit::textChanged, &dialog, update);
    update();
    auto footer = new QHBoxLayout;
    footer->addWidget(count);
    footer->addStretch();
    auto close = new QPushButton("Close");
    footer->addWidget(close);
    layout.addLayout(footer);
    QObject::connect(close, &QPushButton::clicked, &dialog, &QDialog::accept);
    dialog.exec();
}

static QIcon navigationIcon(int page)
{
    QPixmap image(44, 44);
    image.fill(Qt::transparent);
    image.setDevicePixelRatio(2);
    QPainter p(&image);
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(QPen(QColor("#bce5ef"), 1.7, Qt::SolidLine, Qt::RoundCap));
    switch (page)
    {
    case Rooms:
        p.drawRect(5, 3, 12, 16);
        p.drawPoint(14, 12);
        break;
    case Residents:
        p.drawEllipse(8, 3, 6, 6);
        p.drawArc(4, 12, 14, 14, 0, 180 * 16);
        break;
    case Stays:
        p.drawRoundedRect(3, 5, 16, 14, 2, 2);
        p.drawLine(3, 10, 19, 10);
        p.drawLine(7, 3, 7, 7);
        p.drawLine(15, 3, 15, 7);
        break;
    case Rent:
        p.drawRect(4, 2, 14, 18);
        for (int y : {6, 11, 16})
            p.drawLine(7, y, 15, y);
        break;
    case Payments:
        p.drawRoundedRect(2, 5, 18, 13, 2, 2);
        p.drawLine(2, 9, 20, 9);
        p.drawLine(5, 14, 9, 14);
        break;
    case Incidents:
        p.drawLine(11, 2, 2, 19);
        p.drawLine(2, 19, 20, 19);
        p.drawLine(20, 19, 11, 2);
        p.drawLine(11, 8, 11, 12);
        p.drawPoint(11, 16);
        break;
    case Staff:
        p.drawRoundedRect(2, 7, 18, 12, 2, 2);
        p.drawRect(8, 3, 6, 4);
        p.drawLine(2, 12, 20, 12);
        p.drawLine(11, 12, 11, 14);
        break;
    default:
        for (int x : {3, 13})
            for (int y : {3, 13})
                p.drawRect(x, y, 6, 6);
    }
    p.end();
    return QIcon(image);
}

bool confirmRestore(QWidget *parent, const QString &path)
{
    QMessageBox prompt(QMessageBox::Warning, "Restore database", "Replace all current records?",
                       QMessageBox::Yes | QMessageBox::Cancel, parent);
    prompt.setTextFormat(Qt::PlainText);
    prompt.setInformativeText("Only use backups you trust. A recovery copy will be saved before replacement.\n\n" +
                              path);
    prompt.setDefaultButton(QMessageBox::Cancel);
    return prompt.exec() == QMessageBox::Yes;
}

MainWindow::MainWindow(bool demo, DirectoryService &service) : directoryService(service)
{
    Access::require(Access::Role::Administrator);
    this->setWindowTitle("Dormitory Manager");
    this->resize(1160, 720);
    auto palette = this->palette();
    palette.setColor(QPalette::Base, Qt::white);
    palette.setColor(QPalette::Window, QColor("#f3f6fa"));
    palette.setColor(QPalette::Button, Qt::white);
    for (auto role : {QPalette::Text, QPalette::WindowText, QPalette::ButtonText})
        palette.setColor(role, QColor("#172f49"));
    palette.setColor(QPalette::Highlight, QColor("#10665f"));
    palette.setColor(QPalette::HighlightedText, Qt::white);
    this->setPalette(palette);
    QFile theme(":/theme.qss");
    if (!theme.open(QIODevice::ReadOnly))
        throw theme.errorString();
    setStyleSheet(QString::fromUtf8(theme.readAll()));
    this->setObjectName("shell");
    auto root = new QHBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(0);
    auto rail = new QFrame;
    rail->setObjectName("rail");
    auto menu = new QVBoxLayout(rail);
    menu->setContentsMargins(14, 18, 14, 18);
    auto brand = new QLabel("Dormitory\nManager");
    brand->setObjectName("brand");
    menu->addWidget(brand);
    root->addWidget(rail);
    auto layout = new QVBoxLayout;
    layout->setSpacing(14);
    root->addLayout(layout, 1);
    layout->setContentsMargins(24, 22, 24, 20);
    auto header = new QHBoxLayout;
    layout->addLayout(header);
    auto heading = new QLabel("Dormitory Manager");
    heading->setObjectName("heading");
    header->addWidget(heading, 1);
    header->addWidget(new QLabel(demo ? "Demo  /  Changes expire on exit" : "Local database"));
    auto reset = new QPushButton("Reset demo");
    reset->setVisible(demo);
    header->addWidget(reset);
    auto log = new QPushButton("Activity log");
    header->addWidget(log);
    connect(log, &QPushButton::clicked, this, [this] {
        try
        {
            showAuditLog(this);
        }
        catch (const QString &error)
        {
            QMessageBox::warning(this, "Cannot open activity log", error);
        }
    });
    header->addWidget(accountMenu(this, demo));
    search = new QLineEdit;
    search->setPlaceholderText("Search this section   (Ctrl+F)");
    search->setAccessibleName("Search this section");
    search->setClearButtonEnabled(true);
    auto filters = new QHBoxLayout;
    layout->addLayout(filters);
    filters->addWidget(search, 1);
    auto addStaff = new QPushButton("Add staff member");
    addStaff->setObjectName("primary");
    filters->addWidget(addStaff);
    auto report = new QPushButton("Report incident");
    report->setObjectName("primary");
    filters->addWidget(report);
    auto shortcut = new QShortcut(QKeySequence::Find, this);
    QObject::connect(shortcut, &QShortcut::activated, this, [this] {
        search->setFocus();
        search->selectAll();
    });
    auto profile = new QPushButton("View profile");
    profile->setObjectName("primary");
    profile->setEnabled(false);
    filters->addWidget(profile);
    auto paymentDetails = new QPushButton("View payment");
    paymentDetails->setEnabled(false);
    filters->addWidget(paymentDetails);
    auto financial = new QPushButton("Payment report");
    filters->addWidget(financial);
    QObject::connect(financial, &QPushButton::clicked, this, [this] { showPaymentReport(this); });
    auto print = new QPushButton("Print / PDF");
    filters->addWidget(print);
    auto actions = new QHBoxLayout;
    layout->addLayout(actions);
    tabs = new QStackedWidget;
    layout->addWidget(tabs);
    QStringList names;
    for (const auto &spec : tableDefinitions())
    {
        if (spec.section != pages.size())
            throw QString("Invalid section order.");
        auto page = new TablePage(spec, tabs);
        tabs->addWidget(page);
        pages.append(page);
        names.append(spec.title);
        connect(search, &QLineEdit::textChanged, page, &TablePage::setFilter);
    }
    auto archive = new QPushButton("Archive selected");
    auto archived = new QPushButton("View archive");
    archive->setObjectName("archiveSelected");
    archived->setObjectName("archivedRecords");
    filters->insertWidget(filters->count() - 1, archive);
    filters->insertWidget(filters->count() - 1, archived);
    auto updateArchive = [=] {
        const int page = tabs->currentIndex();
        bool available = page == Residents || page == Staff || page == Rooms;
        archive->setVisible(available);
        archived->setVisible(available);
        archive->setEnabled(available && pages.at(page)->table()->selectionModel()->hasSelection());
    };
    for (auto section : {Rooms, Residents, Staff})
    {
        auto table = pages.at(section)->table();
        connect(table->selectionModel(), &QItemSelectionModel::selectionChanged, archive, updateArchive);
        connect(table->model(), &QAbstractItemModel::modelReset, archive, updateArchive);
    }
    auto manage = [=](bool restore) {
        int page = tabs->currentIndex();
        if (page != Rooms && page != Residents && page != Staff)
            return;
        auto kind = page == Rooms       ? Archive::Kind::Room
                    : page == Residents ? Archive::Kind::Resident
                                        : Archive::Kind::Staff;
        auto rows = pages.at(page)->table()->selectionModel()->selectedRows();
        try
        {
            bool changed = restore
                               ? showArchive(this, kind, names.at(page))
                               : rows.size() == 1 && confirmArchive(this, kind, rows.first().data().toInt(),
                                                                    rows.first().siblingAtColumn(1).data().toString());
            if (changed)
            {
                search->clear();
                reloadAfterSave();
            }
        }
        catch (const QString &error)
        {
            QMessageBox::warning(this, "Cannot update archive", error);
        }
    };
    connect(archive, &QPushButton::clicked, this, [=] { manage(false); });
    connect(archived, &QPushButton::clicked, this, [=] { manage(true); });
    auto updateProfileButton = [=] {
        int page = tabs->currentIndex();
        profile->setEnabled((page == Rooms || page == Residents) &&
                            pages.at(page)->table()->selectionModel()->hasSelection());
    };
    for (auto section : {Rooms, Residents})
    {
        auto table = pages.at(section)->table();
        connect(table->selectionModel(), &QItemSelectionModel::selectionChanged, profile, updateProfileButton);
        connect(table->model(), &QAbstractItemModel::modelReset, profile, updateProfileButton);
    }
    connect(profile, &QPushButton::clicked, this, [=] {
        int page = tabs->currentIndex();
        if (page != Rooms && page != Residents)
            return;
        auto selected = pages.at(page)->table()->selectionModel()->selectedRows();
        if (selected.size() != 1)
            return;
        int id = selected.first().data().toInt();
        if (page == Rooms ? showRoomProfile(this, id) : showResidentProfile(this, directoryService, id))
            reloadAfterSave();
    });
    auto stays = pages.at(Stays)->table();
    auto dates = new QPushButton("Correct dates");
    dates->setEnabled(false);
    filters->insertWidget(1, dates);
    connect(stays->selectionModel(), &QItemSelectionModel::selectionChanged, dates,
            [=] { dates->setEnabled(stays->selectionModel()->hasSelection()); });
    connect(stays->model(), &QAbstractItemModel::modelReset, dates, [=] { dates->setEnabled(false); });
    auto openDates = [this, stays] {
        auto rows = stays->selectionModel()->selectedRows();
        if (rows.size() != 1)
            return;
        try
        {
            if (showStayDates(this, rows.first().data().toInt()))
                reloadAfterSave();
        }
        catch (const QString &error)
        {
            QMessageBox::warning(this, "Cannot open stay", error);
        }
    };
    connect(dates, &QPushButton::clicked, this, openDates);
    connect(stays, &QTableView::activated, this, openDates);
    auto payments = pages.at(Payments)->table();
    auto openPayment = [this, payments] {
        auto rows = payments->selectionModel()->selectedRows();
        if (rows.size() != 1)
            return;
        try
        {
            if (showPayment(this, rows.first().data().toInt()))
                reloadAfterSave();
        }
        catch (const QString &error)
        {
            QMessageBox::warning(this, "Cannot open payment", error);
        }
    };
    connect(payments->selectionModel(), &QItemSelectionModel::selectionChanged, paymentDetails,
            [=] { paymentDetails->setEnabled(payments->selectionModel()->hasSelection()); });
    connect(payments->model(), &QAbstractItemModel::modelReset, paymentDetails,
            [=] { paymentDetails->setEnabled(false); });
    connect(paymentDetails, &QPushButton::clicked, this, openPayment);
    connect(payments, &QTableView::activated, this, openPayment);
    auto incidents = pages.at(Incidents)->table();
    auto directory = pages.at(Staff)->table();
    dashboard = new Dashboard([this](Section target) {
        if (target == Rent)
            rent->selectCurrentMonth();
        else
            pages.at(target)->resetScope();
        tabs->setCurrentIndex(target);
    });
    names.append("Dashboard");
    tabs->addWidget(dashboard);
    rent = new RentPage;
    tabs->addWidget(rent);
    names.append("Rent balances");
    connect(search, &QLineEdit::textChanged, rent, &RentPage::filter);
    auto hint = new QLabel("Double-click a row or press Enter to edit.");
    layout->addWidget(hint);
    auto navigation = new QButtonGroup(rail);
    QList<int> order{Overview};
    for (const auto &spec : tableDefinitions())
        order.append(spec.section);
    order.insert(order.indexOf(Payments) + 1, Rent);
    for (int page : order)
    {
        auto item = new QPushButton(navigationIcon(page), "  " + names.at(page));
        item->setObjectName("nav");
        item->setIconSize(QSize(22, 22));
        item->setMinimumWidth(178);
        item->setCheckable(true);
        navigation->addButton(item, page);
        menu->addWidget(item);
    }
    menu->addStretch();
    menu->addWidget(helpButton(this, Access::Role::Administrator, demo,
                               [this] { return static_cast<Section>(tabs->currentIndex()); }));
    QObject::connect(navigation, &QButtonGroup::idClicked, tabs, &QStackedWidget::setCurrentIndex);
    QObject::connect(tabs, &QStackedWidget::currentChanged, this, [=](int page) {
        navigation->button(page)->setChecked(true);
        heading->setText(names.at(page));
        search->clear();
        search->setVisible(page != Overview);
        shortcut->setEnabled(page != Overview);
        hint->setVisible(page == Rooms || page == Residents || page == Staff || page == Incidents);
        addStaff->setVisible(page == Staff);
        report->setVisible(page == Incidents);
        profile->setVisible(page == Residents || page == Rooms);
        profile->setText(page == Rooms ? "View room" : "View profile");
        updateProfileButton();
        updateArchive();
        hint->setText(page == Rooms
                          ? "Select a room to view stays and service mode. Double-click to edit number and capacity."
                      : page == Residents ? "Select a resident to view their profile. Double-click to edit the name."
                                          : "Double-click a row or press Enter to edit.");
        dates->setVisible(page == Stays);
        paymentDetails->setVisible(page == Payments);
        if (page == Payments)
        {
            hint->setText("Select a payment to review its history or save a correction.");
            hint->show();
        }
        if (page == Overview)
        {
            try
            {
                dashboard->refresh();
            }
            catch (const QString &error)
            {
                QMessageBox::warning(this, "Cannot refresh dashboard", error);
            }
        }
        if (page == Rent)
            rent->reload();
        financial->setVisible(page == Payments);
        print->setVisible(page != Overview);
        for (int i = 0; i < actions->count(); ++i)
            actions->itemAt(i)->widget()->setVisible(page != Staff && page != Incidents && page != Rent);
    });
    QObject::connect(print, &QPushButton::clicked, this, [=] {
        if (tabs->currentIndex() == Rent)
        {
            rent->print();
            return;
        }
        auto table = tabs->currentIndex() == Overview ? nullptr : pages.at(tabs->currentIndex())->table();
        if (!table || !table->model()->rowCount())
        {
            QMessageBox::information(this, "Print preview", "No rows to print.");
            return;
        }
        auto subtitle = pages.at(tabs->currentIndex())->reportSubtitle();
        PrintTable::snapshot(*table->model(), names.at(tabs->currentIndex()), subtitle).preview(this);
    });
    tabs->setCurrentIndex(Overview);
    for (int step : {1, -1})
    {
        auto cycle = new QShortcut(QKeySequence(step == 1 ? "Ctrl+Tab" : "Ctrl+Shift+Tab"), this);
        QObject::connect(cycle, &QShortcut::activated, tabs,
                         [=] { tabs->setCurrentIndex((tabs->currentIndex() + step + tabs->count()) % tabs->count()); });
    }
    if (!demo)
        addBackupActions(menu);
    auto connectEditor = [&](QPushButton *add, QTableView *table, int (*edit)(QWidget *, int)) {
        auto change = [=](int id) {
            try
            {
                int result = edit(this, id);
                if (result == QDialog::Accepted)
                {
                    search->clear();
                    pages.at(tabs->currentIndex())->resetScope();
                }
                finishEdit(result);
            }
            catch (const QString &error)
            {
                QMessageBox::warning(this, "Cannot complete action", error);
            }
        };
        QObject::connect(add, &QPushButton::clicked, this, [change] { change(0); });
        QObject::connect(table, &QTableView::activated, this,
                         [change](QModelIndex row) { change(row.siblingAtColumn(0).data().toInt()); });
    };
    connectEditor(addStaff, directory, editStaff);
    connectEditor(report, incidents, editIncident);
    auto button = [&](QString title, int page, std::function<bool()> action) {
        auto b = new QPushButton(title);
        if (title == "Check in")
            b->setObjectName("primary");
        actions->addWidget(b);
        QObject::connect(b, &QPushButton::clicked, this, [=] {
            try
            {
                if (!action())
                    return;
                reloadAfterSave();
                if (page >= 0)
                {
                    search->clear();
                    pages.at(page)->resetScope();
                    tabs->setCurrentIndex(page);
                }
            }
            catch (const QString &err)
            {
                QMessageBox::warning(this, "Cannot complete action", err);
            }
        });
    };
    button("Add room", Rooms,
           [this] { return editEntry(this, directoryService, EntryType::Room, {}) == QDialog::Accepted; });
    button("Add resident", Residents,
           [this] { return editEntry(this, directoryService, EntryType::Resident, {}) == QDialog::Accepted; });
    for (auto section : {Rooms, Residents})
    {
        auto table = pages.at(section)->table();
        connect(table, &QTableView::activated, this, [this, section](const QModelIndex &index) {
            finishEdit(
                editEntry(this, directoryService, section == Rooms ? EntryType::Room : EntryType::Resident, index));
        });
    }
    QObject::connect(reset, &QPushButton::clicked, this, [=] {
        if (QMessageBox::question(this, "Reset demo", "Discard changes and restore the sample records?",
                                  QMessageBox::Yes | QMessageBox::No, QMessageBox::No) != QMessageBox::Yes)
            return;
        try
        {
            resetDemo();
            resetFilters();
            reloadAfterSave();
        }
        catch (const QString &e)
        {
            QMessageBox::warning(this, "Reset failed", e);
        }
    });
    button("Check in", Stays, [this] { return showForm(this, Operation::CheckIn); });
    button("Check out", Stays, [this] { return showForm(this, Operation::CheckOut); });
    button("Record payment", Payments, [this] { return showPayment(this); });
}

void MainWindow::resetFilters()
{
    search->clear();
    rent->selectCurrentMonth();
    for (auto page : pages)
        page->resetScope();
}

void MainWindow::refresh()
{
    dashboard->refresh();
    rent->refresh();
    for (auto page : pages)
        page->refresh();
}

// Only the read phase may be retried after a successful write.
void MainWindow::reloadAfterSave()
{
    for (;;)
    {
        try
        {
            refresh();
            return;
        }
        catch (const QString &error)
        {
            auto reply = QMessageBox::warning(this, "Changes saved",
                                              "Your changes were saved. The screen could not be refreshed. "
                                              "Retry will only reload the data.\n\n" +
                                                  error,
                                              QMessageBox::Retry | QMessageBox::Close, QMessageBox::Retry);
            if (reply != QMessageBox::Retry)
                return;
        }
    }
}

void MainWindow::finishEdit(int result)
{
    if (result == QDialog::Accepted)
        reloadAfterSave();
    else if (result == RefreshRequested)
    {
        try
        {
            refresh();
        }
        catch (const QString &error)
        {
            QMessageBox::warning(this, "Refresh failed", error);
        }
    }
}

void MainWindow::addBackupActions(QVBoxLayout *menu)
{
    auto backupButton = new QPushButton("Back up");
    auto restoreButton = new QPushButton("Restore");
    menu->addWidget(backupButton);
    menu->addWidget(restoreButton);
    QObject::connect(backupButton, &QPushButton::clicked, this, [this] {
        QString name = "Dormitory-" + QDateTime::currentDateTime().toString("yyyyMMdd-HHmmss") + ".sqlite";
        auto path = QFileDialog::getSaveFileName(
            this, "Save unencrypted backup",
            QDir(QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation)).filePath(name),
            "SQLite backup (*.sqlite)");
        if (path.isEmpty())
            return;
        if (!path.endsWith(".sqlite", Qt::CaseInsensitive))
            path += ".sqlite";
        try
        {
            Backup::create(path);
            QMessageBox::information(this, "Backup verified", "Keep this unencrypted file private.\n" + path);
        }
        catch (const QString &error)
        {
            QMessageBox::warning(this, "Backup failed", error);
        }
    });
    QObject::connect(restoreButton, &QPushButton::clicked, this, [=] {
        auto path =
            QFileDialog::getOpenFileName(this, "Choose a trusted backup", QString(), "SQLite backup (*.sqlite)");
        if (path.isEmpty())
            return;
        if (!confirmRestore(this, path))
            return;
        QString recovery;
        try
        {
            recovery = Backup::restore(path);
        }
        catch (const QString &error)
        {
            QMessageBox::warning(this, "Restore failed", error);
            return;
        }
        tabs->setCurrentIndex(Overview);
        resetFilters();
        reloadAfterSave();
        QMessageBox::information(this, "Restore complete", "Previous records were backed up to:\n" + recovery);
    });
}
