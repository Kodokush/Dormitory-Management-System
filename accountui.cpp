#include "accountui.h"
#include "access.h"
#include "forms.h"
#include "help.h"
#include "profiledialog.h"
#include "rent.h"
#include "rentpage.h"
#include "reports.h"
#include "storage.h"
#include "tablepage.h"
#include <QtWidgets>
#include <memory>

namespace
{
using Access::Role;
void style(QWidget &window)
{
    QFile file(":/theme.qss");
    if (!file.open(QIODevice::ReadOnly))
        throw file.errorString();
    window.setObjectName("shell");
    window.setStyleSheet(QString::fromUtf8(file.readAll()));
    auto palette = window.palette();
    palette.setColor(QPalette::Base, Qt::white);
    palette.setColor(QPalette::Window, QColor("#f3f6fa"));
    palette.setColor(QPalette::Text, QColor("#172f49"));
    palette.setColor(QPalette::Highlight, QColor("#10665f"));
    palette.setColor(QPalette::HighlightedText, Qt::white);
    window.setPalette(palette);
}

enum class Action
{
    Setup,
    Login,
    Add,
    Password,
    Demo
};

bool credentials(QWidget *parent, Action action)
{
    QDialog dialog(parent);
    style(dialog);
    bool demo = action == Action::Demo, setup = action == Action::Setup, add = action == Action::Add,
         change = action == Action::Password, signIn = action == Action::Login;
    QString title = demo     ? "Switch demo role"
                    : setup  ? "Create administrator"
                    : add    ? "Create account"
                    : change ? "Change password"
                             : "Sign in";
    dialog.setWindowTitle("Dormitory Manager");
    dialog.setMinimumWidth(460);
    QVBoxLayout layout(&dialog);
    layout.setContentsMargins(28, 26, 28, 26);
    layout.setSpacing(14);
    auto brand = new QLabel("DORMITORY MANAGER    /    " + QString(demo ? "DEMO" : "LOCAL ACCESS"));
    brand->setStyleSheet("color:#10665f;font-size:12px;font-weight:bold");
    layout.addWidget(brand);
    auto heading = new QLabel(title);
    heading->setObjectName("heading");
    layout.addWidget(heading);
    auto hint = new QLabel(
        demo     ? "Sample records only. Switching roles keeps this demo session open."
        : setup  ? "Set up the first administrator for this Windows profile. Keep the password in a safe place."
        : add    ? "Choose the permissions for this local account. Staff job titles do not grant access."
        : change ? "Enter your current password and choose a new one."
                 : "Use your local account to open the residence database.");
    hint->setWordWrap(true);
    layout.addWidget(hint);
    auto form = new QFormLayout;
    form->setSpacing(12);
    layout.addLayout(form);
    QLineEdit user, oldPassword, password, confirm;
    user.setObjectName("username");
    user.setMaxLength(48);
    password.setObjectName("password");
    confirm.setObjectName("confirm");
    for (auto line : {&oldPassword, &password, &confirm})
    {
        line->setEchoMode(QLineEdit::Password);
        line->setMaxLength(256);
    }
    QComboBox role;
    if (!demo && !change)
        form->addRow("&Username", &user);
    if (demo || add)
    {
        for (auto r : {Role::Administrator, Role::Accountant, Role::Technician, Role::Security})
            role.addItem(Access::label(r), int(r));
        role.setPlaceholderText("Select a role");
        role.setCurrentIndex(-1);
        form->addRow("&Role", &role);
    }
    if (change)
        form->addRow("Current password", &oldPassword);
    if (!demo)
    {
        form->addRow(change ? "New password" : "&Password", &password);
        if (!signIn)
        {
            password.setPlaceholderText("At least 15 characters");
            form->addRow("Confirm password", &confirm);
        }
    }
    auto error = new QLabel;
    error->setObjectName("error");
    error->setWordWrap(true);
    error->setTextFormat(Qt::PlainText);
    error->setStyleSheet("color:#a53923");
    error->hide();
    layout.addWidget(error);
    QDialogButtonBox buttons(QDialogButtonBox::Cancel);
    auto submit = buttons.addButton(title, QDialogButtonBox::AcceptRole);
    submit->setDefault(true);
    submit->setObjectName("primary");
    layout.addWidget(&buttons);
    QObject::connect(&buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    QObject::connect(&buttons, &QDialogButtonBox::accepted, &dialog, [&] {
        try
        {
            if ((demo || add) && role.currentIndex() < 0)
                throw QString("Select a role.");
            if (!demo && !signIn && password.text() != confirm.text())
                throw QString("The passwords do not match.");
            auto choice = Role(role.currentData().toInt());
            if (demo)
                Access::demo(choice);
            else if (setup)
                Access::setup(user.text(), password.text());
            else if (signIn)
                Access::signIn(user.text(), password.text());
            else if (add)
                Access::create(user.text(), choice, password.text());
            else
                Access::changePassword(oldPassword.text(), password.text());
            dialog.accept();
        }
        catch (const QString &message)
        {
            if (signIn)
            {
                password.clear();
                password.setFocus();
            }
            error->setText(message);
            error->show();
        }
    });
    return dialog.exec() == QDialog::Accepted;
}

void manage(QWidget *parent)
{
    QDialog dialog(parent);
    dialog.setWindowTitle("Local accounts");
    dialog.resize(520, 360);
    QVBoxLayout layout(&dialog);
    QListWidget list;
    layout.addWidget(&list);
    QDialogButtonBox buttons(QDialogButtonBox::Close);
    auto add = buttons.addButton("Create account", QDialogButtonBox::ActionRole);
    auto toggle = buttons.addButton("Disable", QDialogButtonBox::ActionRole);
    layout.addWidget(&buttons);
    auto reload = [&] {
        list.clear();
        toggle->setEnabled(false);
        for (auto a : Access::accounts())
        {
            auto item = new QListWidgetItem(
                a.name + "    /    " + Access::label(a.role) + (a.enabled ? "" : "    /    Disabled"), &list);
            item->setData(Qt::UserRole, a.name);
            item->setData(Qt::UserRole + 1, a.enabled);
        }
    };
    auto self = Access::current().name;
    QObject::connect(&list, &QListWidget::currentItemChanged, &dialog, [&](QListWidgetItem *item) {
        toggle->setEnabled(item && item->data(Qt::UserRole).toString() != self);
        toggle->setText(item && !item->data(Qt::UserRole + 1).toBool() ? "Enable" : "Disable");
    });
    QObject::connect(&buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    QObject::connect(add, &QPushButton::clicked, &dialog, [&] {
        try
        {
            if (credentials(&dialog, Action::Add))
                reload();
        }
        catch (const QString &e)
        {
            QMessageBox::warning(&dialog, "Accounts", e);
        }
    });
    QObject::connect(toggle, &QPushButton::clicked, &dialog, [&] {
        auto item = list.currentItem();
        if (!item)
            return;
        try
        {
            Access::setEnabled(item->data(Qt::UserRole).toString(), !item->data(Qt::UserRole + 1).toBool());
            reload();
        }
        catch (const QString &e)
        {
            QMessageBox::warning(&dialog, "Accounts", e);
        }
    });
    reload();
    dialog.exec();
}
} // namespace

bool login(bool demo)
{
    return credentials(nullptr, demo ? Action::Demo : Access::needsSetup() ? Action::Setup : Action::Login);
}

QPushButton *accountMenu(QWidget *window, bool demo)
{
    auto active = Access::current();
    auto button = new QPushButton(demo ? "Switch role" : "Account");
    button->setObjectName("account");
    button->setToolTip(active.name + " / " + Access::label(active.role));
    auto leave = [window] {
        window->setProperty("switchSession", true);
        window->close();
    };
    if (demo)
        QObject::connect(button, &QPushButton::clicked, window, leave);
    else
    {
        auto menu = new QMenu(button);
        menu->setStyleSheet("QMenu{background:white;color:#172f49;} QMenu::item{padding:9px 16px;} "
                            "QMenu::item:selected{background:#10665f;color:white;}");
        menu->addSection(active.name + " / " + Access::label(active.role));
        if (active.role == Role::Administrator)
            menu->addAction("Manage accounts", window, [window] {
                try
                {
                    manage(window);
                }
                catch (const QString &e)
                {
                    QMessageBox::warning(window, "Accounts", e);
                }
            });
        menu->addAction("Change password", window, [window] {
            try
            {
                credentials(window, Action::Password);
            }
            catch (const QString &e)
            {
                QMessageBox::warning(window, "Account", e);
            }
        });
        menu->addSeparator();
        menu->addAction("Sign out", window, leave);
        button->setMenu(menu);
    }
    return button;
}

// Only construct models available to the signed-in role.
QWidget *roleWindow(bool demo)
{
    auto account = Access::current();
    auto role = account.role;
    if (role != Role::Technician && role != Role::Security && role != Role::Accountant)
        throw QString("Unknown workspace.");
    auto owner = std::make_unique<QWidget>();
    auto window = owner.get();
    window->setWindowTitle("Dormitory Manager");
    style(*window);
    window->resize(1110, 680);
    auto layout = new QVBoxLayout(window);
    layout->setContentsMargins(24, 22, 24, 20);
    layout->setSpacing(14);
    auto header = new QHBoxLayout;
    layout->addLayout(header);
    auto title = new QLabel(Access::label(role));
    title->setObjectName("heading");
    header->addWidget(title, 1);
    header->addWidget(new QLabel(account.name));
    header->addWidget(accountMenu(window, demo));
    auto summary = new QLabel;
    summary->setObjectName("section");
    layout->addWidget(summary);
    auto actions = new QHBoxLayout;
    layout->addLayout(actions);
    auto search = new QLineEdit;
    search->setPlaceholderText("Search this section");
    search->setClearButtonEnabled(true);
    actions->addWidget(search, 1);
    auto section = role == Role::Accountant ? Payments : role == Role::Technician ? Rooms : Incidents;
    auto page = new TablePage(tableDefinitions().at(section));
    auto table = page->table();
    auto tabs = new QTabWidget;
    tabs->addTab(page, tableDefinitions().at(section).title);
    header->insertWidget(
        2, helpButton(window, role, demo, [tabs, section] { return tabs->currentIndex() == 1 ? Rent : section; }));
    layout->addWidget(tabs);
    RentPage *rent = nullptr;
    if (role == Role::Accountant)
    {
        rent = new RentPage;
        tabs->addTab(rent, "Rent balances");
        QObject::connect(search, &QLineEdit::textChanged, rent, &RentPage::filter);
    }
    QObject::connect(search, &QLineEdit::textChanged, page, &TablePage::setFilter);
    auto refresh = [=] {
        Access::require(role);
        page->refresh();
        if (rent)
            rent->refresh();
        if (role == Role::Accountant)
        {
            auto today = QDate::currentDate();
            auto report = paymentReport(QDate(today.year(), today.month(), 1), today);
            summary->setText(QString("This month    /    EUR %1 received    /    %2 payments")
                                 .arg(rentEuros(report.cents))
                                 .arg(report.count));
        }
        else if (role == Role::Security)
        {
            auto q = run("SELECT count(*),sum(status='Open'),sum(status='In review') FROM incidents");
            if (!q.next())
                throw QString("Cannot load incident totals.");
            summary->setText(QString("%1 incidents    /    %2 open    /    %3 in review")
                                 .arg(q.value(0).toInt())
                                 .arg(q.value(1).toInt())
                                 .arg(q.value(2).toInt()));
        }
        else
        {
            auto q = run("SELECT count(*),sum(mode='Maintenance'),sum(mode='Out of service') FROM active_rooms");
            if (!q.next())
                throw QString("Cannot load room totals.");
            summary->setText(QString("%1 rooms    /    %2 in maintenance    /    %3 out of service")
                                 .arg(q.value(0).toInt())
                                 .arg(q.value(1).toInt())
                                 .arg(q.value(2).toInt()));
        }
    };
    auto perform = [=](auto operation) {
        try
        {
            Access::require(role);
            if (!operation())
                return;
        }
        catch (const QString &error)
        {
            QMessageBox::warning(window, "Cannot complete action", error);
            return;
        }
        try
        {
            refresh();
        }
        catch (const QString &error)
        {
            QMessageBox::warning(window, "Changes saved", "Refresh failed. " + error);
        }
    };
    auto action = [=](QString text, auto operation) {
        auto b = new QPushButton(text);
        actions->addWidget(b);
        QObject::connect(b, &QPushButton::clicked, window, [=] { perform(operation); });
        QObject::connect(tabs, &QTabWidget::currentChanged, b, [=](int index) { b->setVisible(index == 0); });
        return b;
    };
    if (role == Role::Accountant)
    {
        action("Record payment", [=] { return showPayment(window); });
        action("Payment report", [=] {
            showPaymentReport(window);
            return false;
        });
    }
    if (role == Role::Security)
        action("Report incident", [=] { return editIncident(window) == QDialog::Accepted; });
    auto edit = [=] {
        auto rows = table->selectionModel()->selectedRows();
        if (rows.size() != 1)
            throw QString("Select one row first.");
        auto id = rows.first().data().toInt();
        if (role == Role::Accountant)
            return showPayment(window, id);
        if (role == Role::Technician)
            return showRoomProfile(window, id);
        return editIncident(window, id) != QDialog::Rejected;
    };
    auto button = action(role == Role::Technician ? "Service mode"
                         : role == Role::Security ? "Edit incident"
                                                  : "View payment",
                         edit);
    button->setObjectName("primary");
    QObject::connect(table, &QTableView::activated, button, [=] { perform(edit); });
    QObject::connect(tabs, &QTabWidget::currentChanged, search, [=] { search->clear(); });
    refresh();
    return owner.release();
}
