#include "access.h"
#include "accountui.h"
#include "archive.h"
#include "audit.h"
#include "backup.h"
#include "columnfilter.h"
#include "dashboarddata.h"
#include "forms.h"
#include "printing.h"
#include "rent.h"
#include "rentpage.h"
#include "reports.h"
#include "residentprofile.h"
#include "roomprofile.h"
#include "services.h"
#include "staydates.h"
#include "storage.h"
#include "tablepage.h"
#include "version.h"
#include "views.h"
#include <QPasswordDigestor>
#include <QPrintPreviewWidget>
#include <QSqlDatabase>
#include <QSqlError>
#include <QtTest>
#include <QtWidgets>
#include <memory>

static int scalar(QString sql)
{
    auto q = run(sql);
    if (!q.next())
        throw QString("Expected a result");
    return q.value(0).toInt();
}

class Workflow : public QObject
{
    Q_OBJECT
    SqlDirectoryRepository repository;
    DirectoryService service{repository};
  private slots:
    void initTestCase()
    {
        openStorage(true);
    }
    void init()
    {
        try
        {
            Access::demo(Access::Role::Administrator);
            resetDemo();
        }
        catch (const QString &error)
        {
            QFAIL(qPrintable(error));
        }
    }
    void localAccounts()
    {
        using Access::Role;
        Access::open();
        QVERIFY(Access::needsSetup());
        QVERIFY_THROWS_EXCEPTION(QString, Access::current());
        QVERIFY_THROWS_EXCEPTION(QString, Access::setup("operator", "short"));
        auto dir = qEnvironmentVariable("DORMITORY_FORM_DIR");
        const QString pass = "Example only 2026!";
        QTimer::singleShot(0, [&] {
            auto form = QApplication::activeModalWidget();
            if (!dir.isEmpty())
                form->grab().save(dir + "/setup.png");
            form->findChild<QLineEdit *>("username")->setText("operator");
            form->findChild<QLineEdit *>("password")->setText(pass);
            form->findChild<QLineEdit *>("confirm")->setText(pass);
            form->findChild<QPushButton *>("primary")->click();
            if (form->isVisible())
                form->close();
        });
        QVERIFY(login(false));
        QVERIFY(!Access::needsSetup());
        {
            QSqlQuery check(QSqlDatabase::database("local-accounts"));
            QVERIFY(check.exec("SELECT salt,digest FROM accounts"));
            QVERIFY(check.next());
            QCOMPARE(check.value(1).toByteArray(),
                     QPasswordDigestor::deriveKeyPbkdf2(QCryptographicHash::Sha256, pass.toUtf8(),
                                                        check.value(0).toByteArray(), 600000, 32));
        }
        QVERIFY(Access::current().role == Role::Administrator);
        QVERIFY_THROWS_EXCEPTION(QString, Access::setup("second", pass));
        QVERIFY_THROWS_EXCEPTION(QString, Access::setEnabled("OPERATOR", false));
        Access::create("finance", Role::Accountant, pass);
        QCOMPARE(Access::accounts().size(), 2);
        Access::setEnabled("finance", false);
        Access::signOut();
        QVERIFY_THROWS_EXCEPTION(QString, Access::signIn("finance", pass));
        QVERIFY_THROWS_EXCEPTION(QString, recordPayment(1, 1500));
        QTimer::singleShot(0, [&] {
            auto form = QApplication::activeModalWidget();
            if (!dir.isEmpty())
                form->grab().save(dir + "/login.png");
            form->findChild<QLineEdit *>("username")->setText("Operator");
            form->findChild<QLineEdit *>("password")->setText(pass);
            form->findChild<QPushButton *>("primary")->click();
            if (form->isVisible())
                form->close();
        });
        QVERIFY(login(false));
        Access::setEnabled("finance", true);
        Access::signIn("finance", pass);
        QVERIFY_THROWS_EXCEPTION(QString, Access::accounts());
        QVERIFY_THROWS_EXCEPTION(QString, Access::create("third", Role::Administrator, pass));
        Access::changePassword(pass, pass + "2");
        QVERIFY_THROWS_EXCEPTION(QString, Access::signIn("finance", pass));
        Access::signIn("finance", pass + "2");
        QVERIFY(Access::current().role == Role::Accountant);
        {
            QSqlQuery disabled(QSqlDatabase::database("local-accounts"));
            QVERIFY(disabled.exec("UPDATE accounts SET enabled=0 WHERE name='finance'"));
            QVERIFY_THROWS_EXCEPTION(QString, recordPayment(1, 100));
        }
        Access::close();
    }

    void helpGuide()
    {
        MainWindow window(true, service);
        window.setAttribute(Qt::WA_DontShowOnScreen);
        window.show();
        auto tabs = window.findChild<QStackedWidget *>();
        tabs->setCurrentIndex(Stays);
        auto button = window.findChild<QPushButton *>("helpButton");
        QVERIFY(button);
        QCOMPARE(button->shortcut(), QKeySequence(Qt::Key_F1));
        QString initial, version, aboutText;
        bool complete = true, empty = false, searchWorks = false;
        QTimer::singleShot(0, [&] {
            auto guide = QApplication::activeModalWidget();
            auto list = guide->findChild<QListWidget *>("helpTopics");
            auto body = guide->findChild<QTextBrowser *>("helpArticle");
            auto search = guide->findChild<QLineEdit *>();
            initial = list->currentItem()->text();
            auto path = qEnvironmentVariable("DORMITORY_FORM_DIR");
            if (!path.isEmpty())
                guide->grab().save(path + "/help.png");
            for (int i = 0; i < list->count(); ++i)
            {
                list->setCurrentRow(i);
                complete &= body->toPlainText().size() > 100;
            }
            search->setText("no such topic 999");
            empty = !list->count() && body->toPlainText().contains("No matching");
            search->setText("Billing month");
            searchWorks = !list->findItems("Payments", Qt::MatchExactly).isEmpty();
            search->clear();
            QTimer::singleShot(0, [&] {
                auto about = QApplication::activeModalWidget();
                version = about->findChild<QLabel *>("appVersion")->text();
                for (auto label : about->findChildren<QLabel *>())
                    aboutText += label->text();
                if (!path.isEmpty())
                    about->grab().save(path + "/about.png");
                about->close();
            });
            guide->findChild<QPushButton *>("about")->click();
            guide->close();
        });
        button->click();
        QCOMPARE(initial, QString("Stays"));
        QVERIFY(complete && empty && searchWorks);
        QCOMPARE(version, QString("Version ") + appVersion);
        QVERIFY(aboutText.contains(qVersion()) && aboutText.contains("SQLite 3.") && aboutText.contains("Demo mode"));
        QCOMPARE(tabs->currentIndex(), int(Stays));
    }

    void helpShortcut()
    {
        if (QGuiApplication::platformName() != "offscreen")
            return; // Exercise real key dispatch on a virtual display without stealing desktop focus.
        MainWindow window(true, service);
        window.show();
        window.activateWindow();
        QTRY_VERIFY(window.isActiveWindow());
        auto pages = window.findChild<QStackedWidget *>();
        pages->setCurrentIndex(Incidents);
        auto search = window.findChild<QLineEdit *>();
        search->setFocus();
        QString topic;
        QTimer observer;
        connect(&observer, &QTimer::timeout, &window, [&] {
            auto guide = QApplication::activeModalWidget();
            if (!guide)
                return;
            auto list = guide->findChild<QListWidget *>("helpTopics");
            if (list && list->currentItem())
                topic = list->currentItem()->text();
            guide->close();
        });
        observer.start(10);
        QTest::keyClick(search, Qt::Key_F1);
        QTRY_COMPARE(topic, QString("Incidents"));
    }

    void roleHelp()
    {
        using Access::Role;
        for (auto role : {Role::Technician, Role::Accountant, Role::Security})
        {
            Access::demo(role);
            std::unique_ptr<QWidget> window(roleWindow(true));
            auto tabs = window->findChild<QTabWidget *>();
            for (int tab = 0; tab < tabs->count(); ++tab)
            {
                tabs->setCurrentIndex(tab);
                QString initial;
                QStringList topics;
                QTimer::singleShot(0, [&] {
                    auto guide = QApplication::activeModalWidget();
                    auto list = guide->findChild<QListWidget *>("helpTopics");
                    initial = list->currentItem()->text();
                    for (int i = 0; i < list->count(); ++i)
                        topics << list->item(i)->text();
                    guide->close();
                });
                window->findChild<QPushButton *>("helpButton")->click();
                QCOMPARE(initial, role == Role::Technician ? QString("Room service") : tabs->tabText(tab));
                QVERIFY(!topics.contains("Archive and history") && !topics.contains("Backup and restore"));
                QCOMPARE(topics.contains("Payments"), role == Role::Accountant);
            }
        }
    }

    void rolePermissions()
    {
        using Access::Role;
        auto dir = qEnvironmentVariable("DORMITORY_FORM_DIR");
        for (auto role : {Role::Technician, Role::Accountant, Role::Security})
        {
            Access::demo(role);
            std::unique_ptr<QWidget> window(roleWindow(true));
            QVERIFY(!window->findChild<QPushButton *>("receiptsCard"));
            QVERIFY_THROWS_EXCEPTION(QString, service.saveResident("Forbidden"));
            QVERIFY_THROWS_EXCEPTION(QString, checkIn(4, 4));
            QVERIFY_THROWS_EXCEPTION(QString, loadDashboard(QDate::currentDate()));
            if (role != Role::Technician)
                QVERIFY_THROWS_EXCEPTION(QString, loadRoomProfile(1));
            if (role != Role::Accountant)
            {
                QVERIFY_THROWS_EXCEPTION(QString, recordPayment(4, 100));
                QVERIFY_THROWS_EXCEPTION(QString, loadPayment(1));
                QVERIFY_THROWS_EXCEPTION(QString, rentBalances(QDate::currentDate()));
            }
            if (role != Role::Security)
                QVERIFY_THROWS_EXCEPTION(QString,
                                         saveIncident({1, 1, QDate::currentDate(), "Noise", "Sample", "Open"}));
            if (role == Role::Accountant)
            {
                recordPayment(4, 100);
                if (!dir.isEmpty())
                    window->grab().save(dir + "/accountant.png");
            }
            if (role == Role::Technician)
            {
                QVERIFY(loadRoomProfile(1).residents.isEmpty());
                auto room = loadRoomProfile(4);
                saveRoomSettings(room, room.floor, "Maintenance");
                QCOMPARE(loadRoomProfile(4).mode, QString("Maintenance"));
            }
            if (role == Role::Security)
                saveIncident({1, 1, QDate::currentDate(), "Noise", "Sample", "Open"});
            window->findChild<QPushButton *>("account")->click();
            QVERIFY(window->property("switchSession").toBool());
        }
    }

    void directoryValidation()
    {
        struct RecordingRepository final : DirectoryRepository
        {
            QString savedName;
            Room savedRoom{};
            int writes = 0;
            void storeResident(const QString &name, const std::optional<Original<QString>> &) override
            {
                ++writes;
                savedName = name;
            }
            void storeRoom(const Room &room, const std::optional<Original<Room>> &) override
            {
                ++writes;
                savedRoom = room;
            }
        } recording;
        DirectoryService isolated(recording);
        QVERIFY_THROWS_EXCEPTION(QString, isolated.saveResident("  "));
        QVERIFY_THROWS_EXCEPTION(QString, isolated.saveRoom("A", 0));
        QCOMPARE(recording.writes, 0);
        isolated.saveResident("  Alex  ");
        isolated.saveRoom(" A ", 2);
        QCOMPARE(recording.savedName, QString("Alex"));
        QCOMPARE(recording.savedRoom.number, QString("A"));
        QCOMPARE(recording.savedRoom.capacity, 2);
        QCOMPARE(recording.writes, 2);
    }
    void capacity()
    {
        QVERIFY_THROWS_EXCEPTION(QString, run("INSERT INTO stays(resident,room) VALUES(4,2)"));
        QVERIFY_THROWS_EXCEPTION(QString, run("UPDATE stays SET room=2 WHERE resident=1"));
        QVERIFY_THROWS_EXCEPTION(QString, run("UPDATE stays SET departure=NULL WHERE resident=5"));
        checkIn(4, 1);
        QVERIFY_THROWS_EXCEPTION(QString, service.saveRoom("A", 1, Original<Room>{1, {"A-101", 2}}));
        QCOMPARE(scalar("SELECT free FROM availability WHERE id=1"), 0);
    }
    void lifecycle()
    {
        QVERIFY_THROWS_EXCEPTION(QString, checkIn(1, 3));
        int id = scalar("SELECT id FROM stays WHERE resident=2");
        checkOut(id);
        QVERIFY_THROWS_EXCEPTION(QString, checkOut(id));
        checkIn(4, 2);
        QCOMPARE(scalar("SELECT count(*) FROM stays WHERE room=2"), 3);
    }
    void edits()
    {
        QVERIFY_THROWS_EXCEPTION(QString, service.saveResident("  "));
        QVERIFY_THROWS_EXCEPTION(QString, service.saveRoom("a-101", 1));
        service.saveResident(" O'Brien ", Original<QString>{1, "Alex Winter"});
        service.saveRoom("Suite", 3, Original<Room>{1, {"A-101", 2}});
        QCOMPARE(scalar("SELECT count(*) FROM residents WHERE name='O''Brien'"), 1);
        QCOMPARE(scalar("SELECT free FROM availability WHERE number='Suite'"), 2);
    }
    void rentCalculation()
    {
        run("DELETE FROM stays");
        run("DELETE FROM rent_rates");
        run("DELETE FROM payments");
        QDate feb(2024, 2, 1);
        run("INSERT INTO stays(resident,room,arrival,departure) VALUES(1,1,'2024-01-01','2024-02-11'),"
            "(1,2,'2024-02-11','2024-04-02'),(2,1,'2024-02-10','2024-02-10')");
        auto rows = rentBalances(feb);
        QCOMPARE(rows.size(), 1);
        QVERIFY(!rows.first().charge);
        auto old = rateHistory(false, 1);
        saveRate(old, feb, 29000);
        QVERIFY_THROWS_EXCEPTION(QString, saveRate(old, feb, 1));
        saveRate(rateHistory(false, 2), feb, 58000);
        rows = rentBalances(feb);
        QCOMPARE(rows.first().charge.value(), 48000);
        QCOMPARE(rows.first().status, QString("Unpaid"));
        saveRate(rateHistory(true, 1), feb, 35000);
        saveRate(rateHistory(true, 1), feb.addMonths(1), std::nullopt);
        QCOMPARE(rentBalances(feb.addMonths(1)).first().charge.value(), 58000);
        QCOMPARE(rentBalances(feb.addMonths(2)).first().charge.value(), 1933);
        recordPayment(1, {20000, "Cash", "Rent", "2024-02"});
        recordPayment(1, {15000, "Cash", "Deposit", "2024-02"});
        recordPayment(1, {10000, "Cash", "Rent", ""});
        recordPayment(1, {12000, "Cash", "Rent", "2024-03"});
        rows = rentBalances(feb);
        QCOMPARE(rows.first().paid, 20000);
        QCOMPARE(rows.first().charge.value(), 35000);
        QCOMPARE(rows.first().status, QString("Partial"));
        correctPayment(loadPayment(1), {35000, "Cash", "Rent", "2024-02"}, "Correction");
        QCOMPARE(rentBalances(feb).first().status, QString("Paid"));
        recordPayment(1, {1000, "Cash", "Rent", "2024-02"});
        QCOMPARE(rentBalances(feb).first().status, QString("Overpaid"));
        recordPayment(2, {1000, "Cash", "Rent", "2024-02"});
        QCOMPARE(rentBalances(feb).last().status, QString("No stay"));
        run("INSERT INTO stays(resident,room,arrival,departure) VALUES(1,1,'2024-02-06','2024-02-08')");
        QCOMPARE(rentBalances(feb).first().status, QString("Check stays"));
    }
    void rentWindow()
    {
        MainWindow window(true, service);
        auto tabs = window.findChild<QStackedWidget *>();
        tabs->setCurrentIndex(Rent);
        auto page = tabs->currentWidget();
        auto table = page->findChild<QTableWidget *>();
        QCOMPARE(table->rowCount(), 3);
        QCOMPARE(table->item(0, 5)->text(), QString("Paid"));
        QCOMPARE(table->item(1, 5)->text(), QString("Overpaid"));
        QCOMPARE(table->item(2, 5)->text(), QString("Partial"));
        auto path = qEnvironmentVariable("DORMITORY_FORM_DIR");
        if (!path.isEmpty())
        {
            window.show();
            QApplication::processEvents();
            table->selectRow(2);
            window.grab().save(path + "/rent.png");
        }
        for (auto button : page->findChildren<QPushButton *>())
        {
            if (button->text() != "Room rates")
                continue;
            QTimer::singleShot(0, [&] {
                auto form = QApplication::activeModalWidget();
                form->findChild<QComboBox *>()->setCurrentIndex(0);
                form->findChild<QDoubleSpinBox *>()->setValue(340);
                if (!path.isEmpty())
                    form->grab().save(path + "/rates.png");
                form->findChild<QPushButton *>("primary")->click();
            });
            button->click();
            QCOMPARE(table->item(0, 4)->text(), QString("-20.00"));
            auto search = window.findChild<QLineEdit *>();
            search->setText("Sam");
            QVERIFY(table->isRowHidden(0));
            QVERIFY(!table->isRowHidden(2));
            search->clear();
            for (auto action : page->findChildren<QPushButton *>())
            {
                if (action->text() != "Personal rates")
                    continue;
                QTimer::singleShot(0, [] {
                    auto form = QApplication::activeModalWidget();
                    auto target = form->findChild<QComboBox *>();
                    target->setCurrentIndex(target->findData(3));
                    form->findChild<QCheckBox *>()->setChecked(true);
                    form->findChild<QPushButton *>("primary")->click();
                });
                action->click();
            }
            QCOMPARE(table->item(2, 4)->text(), QString("-55.00"));
            return;
        }
        QFAIL("Missing rate editor");
    }
    void paymentCorrections()
    {
        recordPayment(4, {350000, "Cash", "Rent", "2025-01"});
        int paymentId = scalar("SELECT max(id) FROM payments");
        auto original = loadPayment(paymentId);
        QCOMPARE(original.details.period, QString("2025-01"));
        PaymentDetails fixed{35000, "Card", "Deposit", "2025-02"};
        QVERIFY_THROWS_EXCEPTION(QString, correctPayment(original, fixed, "  "));
        QVERIFY_THROWS_EXCEPTION(QString, correctPayment(original, original.details, "No change"));
        QVERIFY_THROWS_EXCEPTION(QString, recordPayment(4, {100, "Cash", "Rent", "2025-13"}));
        QVERIFY_THROWS_EXCEPTION(QString, recordPayment(4, {100, "Invalid", "Rent", ""}));
        QCOMPARE(scalar("SELECT count(*) FROM payments"), 9);
        correctPayment(original, fixed, "Extra zero");
        QVERIFY_THROWS_EXCEPTION(QString, correctPayment(original, {1100}, "Stale"));
        QCOMPARE(scalar("SELECT cents FROM payments WHERE resident=4"), 350000);
        auto current = loadPayment(paymentId);
        QCOMPARE(current.history.size(), 2);
        QCOMPARE(current.details.method, QString("Card"));
        QCOMPARE(current.details.purpose, QString("Deposit"));
        QCOMPARE(current.details.period, QString("2025-02"));
        QCOMPARE(loadProfile(4).totalCents, 35000);
        correctPayment(current, {34000}, "Second correction");
        auto report = paymentReport(QDate::currentDate(), QDate::currentDate());
        QCOMPARE(report.count, 4);
        QCOMPARE(report.cents, 136550);
        QCOMPARE(loadPayment(paymentId).history.size(), 3);
        QCOMPARE(loadProfile(4).totalCents, 34000);
    }
    void correctionWindow()
    {
        correctPayment(loadPayment(3), {30000, "Cash", "Rent", "2026-01"}, "Receipt amount");
        MainWindow window(true, service);
        auto tabs = window.findChild<QStackedWidget *>();
        tabs->setCurrentIndex(Payments);
        auto table = tabs->currentWidget()->findChild<QTableView *>();
        table->selectRow(0);
        for (auto button : window.findChildren<QPushButton *>())
        {
            if (button->text() != "View payment")
                continue;
            QVERIFY(button->isEnabled());
            bool disabled = false;
            QTimer::singleShot(0, [&] {
                auto form = QApplication::activeModalWidget();
                auto save = form->findChild<QPushButton *>("primary");
                disabled = !save->isEnabled();
                auto path = qEnvironmentVariable("DORMITORY_FORM_DIR");
                if (!path.isEmpty())
                    form->grab().save(path + "/correction.png");
                form->findChild<QDoubleSpinBox *>()->setValue(301.25);
                form->findChild<QLineEdit *>("reason")->setText("Receipt verified");
                save->click();
            });
            button->click();
            QVERIFY(disabled);
            QCOMPARE(table->model()->index(0, 4).data().toString(), QString("301.25"));
            QCOMPARE(loadPayment(3).revision, 2);
            auto folder = qEnvironmentVariable("DORMITORY_FORM_DIR");
            if (!folder.isEmpty())
            {
                window.show();
                QApplication::processEvents();
                window.grab().save(folder + "/payments-table.png");
            }
            return;
        }
        QFAIL("Missing payment action");
    }
    void payments()
    {
        QVERIFY_THROWS_EXCEPTION(QString, recordPayment(2, 0));
        QVERIFY_THROWS_EXCEPTION(QString, recordPayment(99, 1250));
        recordPayment(4, 1250);
        QCOMPARE(scalar("SELECT cents FROM payments WHERE resident=4"), 1250);
        resetDemo();
        QCOMPARE(scalar("SELECT count(*) FROM payments"), 8);
    }
    void exactMatch()
    {
        run("INSERT INTO residents(id,name) VALUES(10,'Alex Winter'),(11,'Test [1]')");
        TablePage page(tableDefinitions().at(Residents));
        auto table = page.table();
        auto model = table->model();
        auto column = page.findChild<QComboBox *>("filterColumn");
        auto text = page.findChild<QLineEdit *>("exactValue");
        QVERIFY(text && column);
        text->setText("1");
        QCOMPARE(model->rowCount(), 1);
        QCOMPARE(model->index(0, 0).data().toInt(), 1);
        QTest::keyClick(text, Qt::Key_Return);
        QCOMPARE(table->selectionModel()->selectedRows().size(), 1);
        column->setCurrentIndex(1);
        QVERIFY(text->text().isEmpty());
        text->setText("alex WINTER");
        QCOMPARE(model->rowCount(), 2);
        page.setFilter("Unassigned");
        QCOMPARE(model->rowCount(), 1);
        QCOMPARE(model->index(0, 0).data().toInt(), 10);
        page.refresh();
        auto report = PrintTable::snapshot(*model, "Residents", page.reportSubtitle());
        QCOMPARE(report.rows.size(), 1);
        QVERIFY(report.subtitle.contains("Exact match on Resident"));
        page.setFilter("");
        text->setText("Test [1]");
        QCOMPARE(model->rowCount(), 1);
        page.resetScope();
        table->sortByColumn(0, Qt::AscendingOrder);
        QCOMPARE(model->index(1, 0).data().toInt(), 2);
        QCOMPARE(model->index(6, 0).data().toInt(), 11);
    }
    void cellFilterAndSort()
    {
        recordPayment(4, 2000);
        recordPayment(4, 10000);
        TablePage page(tableDefinitions().at(Payments));
        auto table = page.table();
        auto model = table->model();
        table->sortByColumn(4, Qt::AscendingOrder);
        QCOMPARE(model->index(0, 4).data().toString(), QString("20.00"));
        QCOMPARE(model->index(1, 4).data().toString(), QString("100.00"));
        auto text = page.findChild<QLineEdit *>("exactValue");
        auto filter = static_cast<ColumnFilter *>(text->parentWidget());
        filter->useCell(model->index(0, 7));
        QCOMPARE(model->rowCount(), 2);
        text->clear();
        QCOMPARE(model->rowCount(), 10);
        filter->useCell(model->index(1, 4));
        QCOMPARE(model->rowCount(), 1);
        QCOMPARE(text->text(), QString("100.00"));
        page.resetScope();
        table->sortByColumn(4, Qt::DescendingOrder);
        QCOMPARE(model->index(0, 4).data().toString(), QString("410.50"));
    }
    void rentSorting()
    {
        auto month = QDate::currentDate().toString("yyyy-MM");
        recordPayment(4, {2000, "Cash", "Rent", month});
        RentPage page;
        page.refresh();
        auto table = page.findChild<QTableWidget *>();
        table->sortByColumn(3, Qt::AscendingOrder);
        QCOMPARE(table->item(0, 3)->text(), QString("20.00"));
        auto text = page.findChild<QLineEdit *>("exactValue");
        text->setText("4");
        table->sortByColumn(3, Qt::DescendingOrder);
        QCOMPARE(table->item(3, 0)->text(), QString("4"));
        QVERIFY(!table->isRowHidden(3));
        QVERIFY(table->isRowHidden(0));
        page.refresh();
        QCOMPARE(table->item(3, 3)->text(), QString("20.00"));
        QVERIFY(!table->isRowHidden(3));
        text->clear();
        table->sortByColumn(4, Qt::AscendingOrder);
        QCOMPARE(table->item(0, 4)->text(), QString("-35.00"));
    }
    void standaloneTable()
    {
        TablePage page({Residents, "Test residents", "No test residents.", "SELECT name FROM residents ORDER BY name"});
        auto model = page.table()->model();
        QCOMPARE(model->rowCount(), 5);
        page.setFilter("WinTER");
        QCOMPARE(model->rowCount(), 1);
        run("UPDATE residents SET name='Alex Snow' WHERE id=1");
        page.refresh();
        QCOMPARE(model->rowCount(), 0);
        QVERIFY(page.table()->isHidden());
        QCOMPARE(page.findChild<QLabel *>()->text(), QString("No matches. Try a different search."));
        page.setFilter("");
        QCOMPARE(model->rowCount(), 5);
        QVERIFY(!page.table()->isHidden());
        TablePage empty({Rooms, "Test rooms", "No test rooms.", "SELECT number FROM rooms WHERE 0"});
        QCOMPARE(empty.findChild<QLabel *>()->text(), QString("No test rooms."));
    }
    void stayReport()
    {
        run("UPDATE stays SET arrival='2024-02-28',departure='2024-03-01' WHERE id=1");
        TablePage page(tableDefinitions().at(Stays));
        auto filter = page.findChild<QComboBox *>("scope");
        auto model = page.table()->model();
        QCOMPARE(model->rowCount(), 4);
        filter->setCurrentText("Completed stays");
        QCOMPARE(model->rowCount(), 1);
        QCOMPARE(model->index(0, 6).data().toInt(), 2);
        filter->setCurrentText("Active stays");
        QCOMPARE(model->rowCount(), 3);
        QCOMPARE(model->index(0, 6).data().toInt(), QDate::currentDate().day() - 1);
        page.setFilter("Alex");
        auto report = PrintTable::snapshot(*model, "Stays", page.reportSubtitle());
        QCOMPARE(report.rows.size(), 1);
        QVERIFY(report.subtitle.contains("Active stays"));
        QCOMPARE(report.rows.first().at(2), QString("1"));
        checkOut(scalar("SELECT id FROM stays WHERE resident=1 AND departure IS NULL"));
        page.refresh();
        QCOMPARE(model->rowCount(), 0);
        page.setFilter("");
        QCOMPARE(model->rowCount(), 2);
        page.resetScope();
        QCOMPARE(model->rowCount(), 4);
    }
    void namesakeIncidents()
    {
        run("UPDATE residents SET name='Alex Winter' WHERE id=2");
        saveIncident({1, 1, QDate::currentDate(), "Damage", "Window", "Open"});
        TablePage page(tableDefinitions().at(Incidents));
        auto filter = page.findChild<QComboBox *>("scope");
        auto count = page.findChild<QLabel *>("recordCount");
        filter->setCurrentIndex(filter->findData(1));
        QCOMPARE(page.table()->model()->rowCount(), 2);
        page.setFilter("Noise");
        QCOMPARE(count->text(), QString("Showing 1 of 2"));
        QVERIFY(page.reportSubtitle().contains("Resident #1"));
        page.refresh();
        QCOMPARE(filter->currentData().toInt(), 1);
        page.setFilter("");
        filter->setCurrentIndex(filter->findData(2));
        QCOMPARE(page.table()->model()->rowCount(), 1);
        filter->setCurrentIndex(filter->findData(5));
        QCOMPARE(count->text(), QString("Showing 0 of 0"));
        page.resetScope();
        QCOMPARE(page.table()->model()->rowCount(), 4);
    }
    void activityPages()
    {
        MainWindow window(true, service);
        auto tabs = window.findChild<QStackedWidget *>();
        window.setAttribute(Qt::WA_DontShowOnScreen);
        window.show();
        for (auto section : {Stays, Incidents})
        {
            tabs->setCurrentIndex(section);
            auto scope = tabs->currentWidget()->findChild<QComboBox *>("scope");
            QVERIFY(scope);
            if (section == Stays)
                scope->setCurrentText("Active stays");
            else
            {
                auto page = tabs->currentWidget();
                page->findChild<QComboBox *>("filterColumn")->setCurrentText("Assigned to");
                page->findChild<QLineEdit *>("exactValue")->setText("Kim Novak");
                QCOMPARE(page->findChild<QTableView *>()->model()->rowCount(), 1);
            }
            QApplication::processEvents();
            auto path = qEnvironmentVariable("DORMITORY_FORM_DIR");
            if (!path.isEmpty())
                QVERIFY(window.grab().save(path + (section == Stays ? "/stays.png" : "/incident-filter.png")));
        }
    }
    void search()
    {
        MainWindow window(true, service);
        auto tabs = window.findChild<QStackedWidget *>();
        QVERIFY(tabs);
        QCOMPARE(tabs->currentIndex(), 6);
        const auto screenshot = qEnvironmentVariable("DORMITORY_DEMO_SCREENSHOT");
        if (!screenshot.isEmpty())
            QVERIFY(window.grab().save(screenshot));
        tabs->setCurrentIndex(0);
        auto field = window.findChild<QLineEdit *>();

        QVERIFY(field && tabs);
        auto table = tabs->currentWidget()->findChild<QTableView *>();
        QVERIFY(table);
        QCOMPARE(table->model()->rowCount(), 4);
        field->setText("a-102");
        QCOMPARE(table->model()->rowCount(), 1);
        field->setText("nothing");
        QVERIFY(table->isHidden());
        tabs->setCurrentIndex(1);
        QVERIFY(field->text().isEmpty());
    }
    void dashboardWorkflow()
    {
        MainWindow window(true, service);
        auto tabs = window.findChild<QStackedWidget *>();
        auto usage = window.findChild<QProgressBar *>();
        QVERIFY(usage && tabs);
        QCOMPARE(usage->value(), 38);
        auto click = [&](QString name) {
            for (auto button : window.findChildren<QPushButton *>())
                if (button->text() == name)
                {
                    button->click();
                    return;
                }
            QFAIL("Button missing");
        };
        QTimer::singleShot(0, [] {
            auto form = qobject_cast<QDialog *>(QApplication::activeModalWidget());
            QVERIFY(form);
            auto choices = form->findChildren<QComboBox *>();
            QCOMPARE(choices.size(), 3);
            choices[2]->setCurrentIndex(choices[2]->findData(2));
            QCOMPARE(choices[1]->findData(2), -1);
            auto submit = form->findChild<QPushButton *>("primary");
            QVERIFY(!submit->isEnabled());
            choices[0]->setCurrentIndex(choices[0]->findData(4));
            QVERIFY(!submit->isEnabled());
            choices[1]->setCurrentIndex(choices[1]->findData(1));
            QVERIFY(submit->isEnabled());
            form->findChild<QPushButton *>("primary")->click();
        });
        auto stayFilter = tabs->widget(Stays)->findChild<QComboBox *>("scope");
        stayFilter->setCurrentText("Completed stays");
        click("Check in");
        QCOMPARE(scalar("SELECT staff_id FROM assignments WHERE stay=(SELECT max(id) FROM stays)"), 2);
        QCOMPARE(stayFilter->currentIndex(), 0);
        QCOMPARE(usage->value(), 50);
        QCOMPARE(tabs->currentIndex(), 2);
        QCOMPARE(tabs->currentWidget()->findChild<QTableView *>()->model()->rowCount(), 5);
        auto field = window.findChild<QLineEdit *>();
        field->setText("Alex");
        QTimer::singleShot(0, [] {
            auto form = qobject_cast<QDialog *>(QApplication::activeModalWidget());
            auto choice = form->findChild<QComboBox *>();
            auto submit = form->findChild<QPushButton *>("primary");
            QVERIFY(!submit->isEnabled());
            choice->setCurrentIndex(0);
            QVERIFY(submit->isEnabled());
            form->reject();
        });
        click("Check out");
        QCOMPARE(field->text(), QString("Alex"));
        QCOMPARE(usage->value(), 50);
        QTimer::singleShot(0, [] {
            auto form = QApplication::activeModalWidget();
            form->findChild<QComboBox *>("responsibleStaff")->setCurrentIndex(1);
            form->findChild<QComboBox *>("method")->setCurrentText("Cash");
            form->findChild<QComboBox *>("purpose")->setCurrentText("Utilities");
            form->findChild<QLineEdit *>("period")->setText("2026-02");
            form->findChild<QDoubleSpinBox *>()->setValue(12.34);
            QVERIFY(!form->findChild<QPushButton *>("primary")->isEnabled());
            form->findChild<QComboBox *>()->setCurrentIndex(1);
            form->findChild<QPushButton *>("primary")->click();
        });
        click("Record payment");
        QCOMPARE(tabs->currentIndex(), 3);
        QCOMPARE(scalar("SELECT cents FROM payments ORDER BY id DESC LIMIT 1"), 1234);
        auto saved = loadPayment(scalar("SELECT max(id) FROM payments"));
        QCOMPARE(saved.details.method, QString("Cash"));
        QCOMPARE(scalar("SELECT staff_id FROM assignments WHERE payment=(SELECT max(id) FROM payments)"), 1);
        QCOMPARE(saved.details.purpose, QString("Utilities"));
        QCOMPARE(saved.details.period, QString("2026-02"));
    }
    void paymentReloadFailure()
    {
        MainWindow window(true, service);
        auto view = run("SELECT sql FROM sqlite_master WHERE name='availability'");
        QVERIFY(view.next());
        auto restore = view.value(0).toString();
        view.finish();
        // Break only the dashboard read. The payment insert can still succeed.
        run("DROP VIEW availability");
        bool warned = false;
        QTimer::singleShot(0, [&] {
            auto form = QApplication::activeModalWidget();
            form->findChild<QComboBox *>()->setCurrentIndex(0);
            form->findChild<QDoubleSpinBox *>()->setValue(42.15);
            form->findChild<QPushButton *>("primary")->click();
            QTimer::singleShot(0, [&] {
                auto message = qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
                run(restore);
                if (!message)
                    return;
                warned = message->windowTitle() == "Changes saved";
                if (auto retry = message->button(QMessageBox::Retry))
                    retry->click();
                else
                    message->reject();
            });
        });
        for (auto button : window.findChildren<QPushButton *>())
        {
            if (button->text() == "Record payment")
            {
                button->click();
                break;
            }
        }
        QVERIFY(warned);
        QCOMPARE(scalar("SELECT count(*) FROM payments WHERE cents=4215"), 1);
        QCOMPARE(window.findChild<QStackedWidget *>()->currentWidget()->findChild<QTableView *>()->model()->rowCount(),
                 9);
    }
    void databaseValidation()
    {
        QCOMPARE(scalar("PRAGMA foreign_keys"), 1);
        QCOMPARE(scalar("PRAGMA user_version"), 8);
        QVERIFY_THROWS_EXCEPTION(QString, run("INSERT INTO rooms(number,capacity) VALUES('Bad',1.5)"));
        QVERIFY_THROWS_EXCEPTION(QString, run("UPDATE rooms SET capacity='oops' WHERE id=1"));
        QVERIFY_THROWS_EXCEPTION(QString, run("INSERT INTO payments(resident,cents) VALUES(1,12.5)"));
        QVERIFY_THROWS_EXCEPTION(QString, run("UPDATE payments SET cents='oops' WHERE id=1"));
        QVERIFY_THROWS_EXCEPTION(QString, run("INSERT INTO payments(resident,cents,paid) VALUES(1,100,'2026-02-30')"));
        QVERIFY_THROWS_EXCEPTION(QString, run("UPDATE stays SET arrival='invalid' WHERE id=1"));
        QVERIFY_THROWS_EXCEPTION(QString,
                                 run("INSERT INTO stays(resident,room,arrival,departure) VALUES(4,1,'x','z')"));
        QVERIFY_THROWS_EXCEPTION(QString, run("UPDATE incidents SET occurred=date('now','localtime','+1 day')"));
        run("INSERT INTO payments(resident,cents,paid) VALUES(1,100,'2024-02-29')");
        QCOMPARE(scalar("SELECT count(*) FROM payments"), 9);
    }
    void schemaVersion()
    {
        run("PRAGMA user_version=9");
        QVERIFY_THROWS_EXCEPTION(QString, initializeSchema());
        QCOMPARE(scalar("PRAGMA user_version"), 9);
        run("PRAGMA user_version=8");
        initializeSchema();
        QCOMPARE(scalar("SELECT count(*) FROM payments"), 8);
    }
    void upgradeStaff()
    {
        run("PRAGMA user_version = 0");
        run("DROP TABLE incidents");
        run("DROP TABLE staff");
        run("DROP TABLE positions");
        initializeSchema();
        initializeSchema();
        QCOMPARE(scalar("SELECT count(*) FROM positions"), 4);
        QCOMPARE(scalar("SELECT count(*) FROM staff"), 0);
        QCOMPARE(scalar("SELECT count(*) FROM stays"), 4);
        QCOMPARE(scalar("SELECT sum(cents) FROM payments"), 277550);
    }
    void staffValidation()
    {
        int role = scalar("SELECT id FROM positions WHERE title='Technician'");
        StaffMember person{" O'Brien ", role, "+49 (30) 123-45", "test@example.org"};
        saveStaff(person);
        int id = scalar("SELECT id FROM staff WHERE name='O''Brien'");
        person.name = person.name.trimmed();
        Original<StaffMember> original{id, person};
        person.positionId = scalar("SELECT id FROM positions WHERE title='Accountant'");
        saveStaff(person, original);
        QCOMPARE(scalar("SELECT position_id FROM staff WHERE name='O''Brien'"), person.positionId);
        QVERIFY_THROWS_EXCEPTION(QString, saveStaff({" ", role, {}, {}}));
        QVERIFY_THROWS_EXCEPTION(QString, saveStaff({"Sam", role, "bad", {}}));
        QVERIFY_THROWS_EXCEPTION(QString, saveStaff({"Sam", role, {}, "bad"}));
        QVERIFY_THROWS_EXCEPTION(QString, run("INSERT INTO staff(name,position_id) VALUES('Sam',-1)"));
        resetDemo();
        QCOMPARE(scalar("SELECT count(*) FROM staff"), 3);
    }
    void staffDirectory()
    {
        MainWindow window(true, service);
        auto pages = window.findChild<QStackedWidget *>();
        pages->setCurrentIndex(4);
        auto table = pages->currentWidget()->findChild<QTableView *>();
        QVERIFY(table && table->isSortingEnabled());
        auto search = window.findChild<QLineEdit *>();
        search->setText("technician");
        QCOMPARE(table->model()->rowCount(), 1);
        QTimer::singleShot(0, [] {
            auto form = QApplication::activeModalWidget();
            form->findChild<QComboBox *>()->setCurrentText("Accountant");
            form->findChild<QDialogButtonBox *>()->button(QDialogButtonBox::Save)->click();
        });
        table->activated(table->model()->index(0, 2));
        search->setText("accountant");
        QCOMPARE(table->model()->rowCount(), 1);
        QCOMPARE(table->model()->index(0, 1).data().toString(), QString("Jonas Meyer"));
        search->clear();
        QCOMPARE(table->model()->rowCount(), 3);
        const auto screenshot = qEnvironmentVariable("DORMITORY_STAFF_SCREENSHOT");
        if (!screenshot.isEmpty())
            QVERIFY(window.grab().save(screenshot));
    }
    void incidentWorkflow()
    {
        Incident event{1, 1, QDate::currentDate(), "Smoking", "Smoke in the hall", "Open"};
        saveIncident(event);
        int id = scalar("SELECT max(id) FROM incidents");
        event.date = event.date.addDays(1);
        QVERIFY_THROWS_EXCEPTION(QString, saveIncident(event));
        event.date = QDate::currentDate();
        event.staff = 999;
        QVERIFY_THROWS_EXCEPTION(QString, saveIncident(event));
        event.staff = 1;
        event.details = " ";
        QVERIFY_THROWS_EXCEPTION(QString, saveIncident(event));
        MainWindow window(true, service);
        auto pages = window.findChild<QStackedWidget *>();
        pages->setCurrentIndex(5);
        auto table = pages->currentWidget()->findChild<QTableView *>();
        QCOMPARE(table->model()->rowCount(), 4);
        QTimer::singleShot(0, [] {
            auto form = QApplication::activeModalWidget();
            for (auto box : form->findChildren<QComboBox *>())
                if (box->findText("Resolved") >= 0)
                    box->setCurrentText("Resolved");
            form->findChild<QDialogButtonBox *>()->button(QDialogButtonBox::Save)->click();
        });
        table->activated(table->model()->index(0, 1));
        QCOMPARE(scalar("SELECT max(id) FROM incidents WHERE status='Resolved'"), id);
        resetDemo();
        QCOMPARE(scalar("SELECT count(*) FROM incidents"), 3);
    }
    void controls()
    {
        MainWindow window(true, service);
        auto path = qEnvironmentVariable("DORMITORY_FORM_DIR");
        for (auto button : window.findChildren<QPushButton *>())
        {
            auto title = button->text();
            if (title != "Add room" && title != "Record payment")
                continue;
            QTimer::singleShot(0, [=] {
                auto form = qobject_cast<QDialog *>(QApplication::activeModalWidget());
                auto up = form->findChild<QPushButton *>("increase");
                auto down = form->findChild<QPushButton *>("decrease");
                QVERIFY(!down->isEnabled());
                up->click();
                QVERIFY(down->isEnabled());
                if (!path.isEmpty())
                {
                    form->grab().save(path + (title == "Add room" ? "/beds.png" : "/payment.png"));
                    if (auto box = form->findChild<QComboBox *>())
                    {
                        box->showPopup();
                        box->view()->window()->grab().save(path + "/popup.png");
                        box->hidePopup();
                    }
                }
                down->click();
                QVERIFY(!down->isEnabled());
                form->reject();
            });
            button->click();
        }
    }
    void wrappedIncidents()
    {
        run("UPDATE incidents SET details=? WHERE id=2",
            {QString("First line\n") + QString("Long description with words. ").repeated(5) + QString(75, 'x')});
        MainWindow window(true, service);
        auto pages = window.findChild<QStackedWidget *>();
        pages->setCurrentIndex(5);
        auto table = pages->currentWidget()->findChild<QTableView *>();
        window.setAttribute(Qt::WA_DontShowOnScreen);
        window.show();
        QApplication::processEvents();
        auto path = qEnvironmentVariable("DORMITORY_FORM_DIR");
        if (!path.isEmpty())
        {
            run("UPDATE incidents SET details=? WHERE id=2",
                {"A chair in the shared kitchen has a loose backrest. It has been taken out of use.\nThe technician "
                 "will inspect the remaining chairs during the next maintenance visit."});
            MainWindow preview(true, service);
            preview.findChild<QStackedWidget *>()->setCurrentIndex(5);
            preview.setAttribute(Qt::WA_DontShowOnScreen);
            preview.show();
            QApplication::processEvents();
            QVERIFY(preview.grab().save(path + "/incidents.png"));
        }
        int narrow = table->rowHeight(1);
        QVERIFY(narrow > table->rowHeight(0));
        const auto initialSize = window.size();
        const int initialWidth = table->columnWidth(6);
        window.resize(initialSize.width() + 800, initialSize.height());
        QTRY_VERIFY(table->columnWidth(6) > initialWidth);
        QTRY_VERIFY(table->rowHeight(1) < narrow);
        window.resize(initialSize);
        QTRY_COMPARE(table->columnWidth(6), initialWidth);
        QTRY_VERIFY(table->rowHeight(1) >= narrow);
    }
    void monthlyReport()
    {
        run("DELETE FROM payments");
        run("INSERT INTO payments(resident,paid,cents) "
            "VALUES(1,'2024-01-30',100),(2,'2024-01-31',105),(1,'2024-02-01',99),(1,'2024-02-29',101),(1,'2024-03-01',"
            "400)");
        QDate first(2024, 1, 31), last(2024, 2, 29);
        auto report = paymentReport(first, last);
        QCOMPARE(report.count, 3);
        QCOMPARE(report.cents, 305);
        QCOMPARE(report.months.size(), 2);
        QVERIFY(report.csv().contains("2024-01-31,2024-02-29,2024-02,2,2.00\r\n"));
        QCOMPARE(paymentReport(first, first).cents, 105);
        QCOMPARE(paymentReport(last.addDays(2), last.addDays(4)).count, 0);
        QVERIFY_THROWS_EXCEPTION(QString, paymentReport(last, first));
    }
    void reportDialog()
    {
        run("INSERT INTO payments(resident,paid,cents) VALUES(1,date('now','localtime','start of month','-1 "
            "month'),30000)");
        MainWindow window(true, service);
        QTimer::singleShot(0, [] {
            auto form = qobject_cast<QDialog *>(QApplication::activeModalWidget());
            auto fields = form->findChildren<QDateEdit *>();
            auto previous = QDate::currentDate().addMonths(-1);
            fields.first()->setDate(QDate(previous.year(), previous.month(), 1));
            auto path = qEnvironmentVariable("DORMITORY_FORM_DIR");
            if (!path.isEmpty())
                form->grab().save(path + "/report.png");
            bool previewReady = false;
            for (auto button : form->findChildren<QPushButton *>())
            {
                if (button->text() != "Print / PDF")
                    continue;
                QTimer::singleShot(0, form, [&previewReady] {
                    auto preview = qobject_cast<QDialog *>(QApplication::activeModalWidget());
                    auto view = preview->findChild<QPrintPreviewWidget *>();
                    previewReady = view && view->pageCount() == 1;
                    preview->reject();
                });
                button->click();
                break;
            }
            int count = form->findChild<QTableWidget *>()->rowCount();
            form->reject();
            QVERIFY(previewReady);
            QCOMPARE(count, 2);
        });
        showPaymentReport(&window);
    }
    void printReports()
    {
        MainWindow window(true, service);
        auto pages = window.findChild<QStackedWidget *>();
        QTemporaryDir temp;
        QVERIFY(temp.isValid());
        auto path = qEnvironmentVariable("DORMITORY_PDF_DIR", temp.path());
        for (int i = 0; i < 6; ++i)
        {
            auto table = pages->widget(i)->findChild<QTableView *>();
            auto title = QStringList{"Rooms", "Residents", "Stays", "Payments", "Staff", "Incidents"}.at(i);
            auto data = PrintTable::snapshot(*table->model(), title, "Demo records");
            QCOMPARE(data.rows.size(), table->model()->rowCount());
            if (i == 5)
                data.rows.first().last() =
                    QString("Long description with punctuation & <plain text>. ").repeated(150) + "End of details";
            auto filename = path + "/" + title + ".pdf";
            QVERIFY(data.exportPdf(filename));
            QFile file(filename);
            QVERIFY(file.open(QIODevice::ReadOnly));
            auto bytes = file.readAll();
            QVERIFY(bytes.startsWith("%PDF-"));
            QVERIFY(bytes.trimmed().endsWith("%%EOF"));
            if (i == 5)
                QVERIFY(bytes.count("/Type /Page") > 2);
        }
        window.findChild<QLineEdit *>()->setText("A-101");
        auto model = pages->widget(0)->findChild<QTableView *>()->model();
        auto filtered = PrintTable::snapshot(*model, "Rooms", "Filtered results");
        QCOMPARE(filtered.rows.size(), 1);
        QCOMPARE(filtered.rows.first().at(1), QString("A-101"));
        QVERIFY(!filtered.exportPdf(temp.path() + "/missing/test.pdf"));
    }
    void spreadsheetExport()
    {
        PrintTable table;
        table.columns = QStringList{"Name", "Notes"};
        table.rows.append(QStringList{"A, B", "a\"b\nc"});
        table.rows.append(QStringList{"  =1+1", "@test"});
        QCOMPARE(table.csv(), QByteArray("\xEF\xBB\xBF\"Name\",\"Notes\"\r\n"
                                         "\"A, B\",\"a\"\"b\nc\"\r\n"
                                         "\"'  =1+1\",\"'@test\"\r\n"));
    }
    void pdfDestination()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const auto name = dir.filePath("report.txt");
        QFile original(name + ".pdf");
        QVERIFY(original.open(QIODevice::WriteOnly));
        original.write("original");
        original.close();
        QVERIFY(PrintTable::confirmPdfPath(nullptr, {}).isEmpty());
        QCOMPARE(PrintTable::confirmPdfPath(nullptr, "receipt.PDF"), QString("receipt.PDF"));
        QCOMPARE(PrintTable::confirmPdfPath(nullptr, "new"), QString("new.pdf"));
        bool checked = false;
        QTimer::singleShot(0, [&] {
            auto box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
            checked = box->informativeText().endsWith("report.txt.pdf") &&
                      box->defaultButton() == box->button(QMessageBox::Cancel);
            box->reject();
        });
        QVERIFY(PrintTable::confirmPdfPath(nullptr, name).isEmpty());
        QVERIFY(checked);
        QVERIFY(original.open(QIODevice::ReadOnly));
        QCOMPARE(original.readAll(), QByteArray("original"));
        QTimer::singleShot(0, [] {
            auto box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
            box->button(QMessageBox::Yes)->click();
        });
        QCOMPARE(PrintTable::confirmPdfPath(nullptr, name), original.fileName());
    }

    void resetRentFilters()
    {
        MainWindow window(true, service);
        auto tabs = window.findChild<QStackedWidget *>();
        tabs->setCurrentIndex(Rent);
        auto page = tabs->currentWidget();
        auto month = page->findChild<QDateEdit *>();
        auto filter = page->findChild<QLineEdit *>("exactValue");
        month->setDate(QDate::currentDate().addMonths(-1));
        filter->setText("999");
        for (auto button : window.findChildren<QPushButton *>())
        {
            if (button->text() != "Reset demo")
                continue;
            QTimer::singleShot(0, [] {
                auto box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
                box->button(QMessageBox::Yes)->click();
            });
            button->click();
            QCOMPARE(month->date(), QDate::currentDate());
            QVERIFY(filter->text().isEmpty());
            auto table = page->findChild<QTableWidget *>();
            QCOMPARE(table->rowCount(), 3);
            QVERIFY(!table->isRowHidden(0));
            return;
        }
        QFAIL("Reset demo unavailable");
    }

    void fileUpgrade()
    {
        QTemporaryDir folder;
        QVERIFY(folder.isValid());
        auto db = QSqlDatabase::database();
        db.close();
        db.setDatabaseName(folder.filePath("previous.sqlite"));
        QVERIFY(db.open());
        // A malformed positions table forces a failure after earlier DDL has run.
        run("CREATE TABLE positions(id INTEGER PRIMARY KEY)");
        run("CREATE TABLE rooms(id INTEGER PRIMARY KEY, number TEXT NOT NULL UNIQUE COLLATE NOCASE, capacity INTEGER "
            "NOT NULL CHECK(capacity>0))");
        run("INSERT INTO rooms(number,capacity) VALUES('Existing',2)");
        QVERIFY_THROWS_EXCEPTION(QString, initializeSchema());
        QCOMPARE(scalar("PRAGMA user_version"), 0);
        QCOMPARE(scalar("SELECT count(*) FROM sqlite_master WHERE name='payments'"), 0);
        run("DROP TABLE positions");
        initializeSchema();
        db.close();
        QVERIFY(db.open());
        initializeSchema();
        QCOMPARE(scalar("PRAGMA user_version"), 8);
        QCOMPARE(scalar("PRAGMA foreign_keys"), 1);
        QCOMPARE(scalar("SELECT capacity FROM rooms WHERE number='Existing'"), 2);
        QVERIFY_THROWS_EXCEPTION(QString, run("UPDATE rooms SET capacity=1.5"));
        try
        {
            Access::open();
            run("PRAGMA query_only=ON");
            QVERIFY_THROWS_EXCEPTION(QString, Access::setup("tester", "Synthetic fixture 1"));
            run("PRAGMA query_only=OFF");
            QVERIFY(Access::needsSetup());
            QCOMPARE(scalar("PRAGMA application_id"), 0);
            run("PRAGMA application_id=0x444D5302");
            Access::open();
            QVERIFY(Access::needsSetup());
            Access::setup("tester", "Synthetic fixture 1");
            QCOMPARE(scalar("PRAGMA application_id"), 0x444D5301);
            for (int state : {0, 0x444D5302})
            {
                run(QString("PRAGMA application_id=%1").arg(state));
                Access::open();
                QVERIFY(!Access::needsSetup());
                QCOMPARE(scalar("PRAGMA application_id"), 0x444D5301);
                QVERIFY_THROWS_EXCEPTION(QString, Access::setup("another", "Synthetic fixture 2"));
            }
            Access::signIn("tester", "Synthetic fixture 1");
            auto oldBackup = folder.filePath("upgraded.sqlite");
            Backup::create(oldBackup);
            run("INSERT INTO rooms(number,capacity) VALUES('  ',1)");
            auto invalidRoom = folder.filePath("invalid-room.sqlite");
            run("VACUUM INTO ?", {invalidRoom});
            Access::close();
            db.close();
            db.setDatabaseName(folder.filePath("different.sqlite"));
            QVERIFY(db.open());
            run("CREATE TABLE rooms(id INTEGER PRIMARY KEY, number TEXT NOT NULL UNIQUE COLLATE NOCASE, capacity "
                "INTEGER "
                "NOT NULL CHECK(capacity>=0))");
            initializeSchema();
            db.close();
            db.setDatabaseName(folder.filePath("clean.sqlite"));
            QVERIFY(db.open());
            initializeSchema();
            Access::open();
            Access::signIn("tester", "Synthetic fixture 1");
            Backup::restore(oldBackup);
            QVERIFY_THROWS_EXCEPTION(QString, Backup::restore(invalidRoom));
            QCOMPARE(scalar("SELECT capacity FROM rooms WHERE number='Existing'"), 2);
            QVERIFY_THROWS_EXCEPTION(QString, Backup::restore(folder.filePath("different.sqlite")));
            QCOMPARE(scalar("SELECT count(*) FROM rooms"), 1);
        }
        catch (const QString &error)
        {
            QFAIL(qPrintable(error));
        }
        Access::close();
        db.close();
        db.setDatabaseName(":memory:");
        QVERIFY(db.open());
        initializeSchema();
    }
    void backupWorkflow()
    {
        QTemporaryDir folder;
        QVERIFY(folder.isValid());
        auto path = folder.filePath("O'Brien.sqlite");
        QVERIFY_THROWS_EXCEPTION(QString, Backup::create(path));
        auto db = QSqlDatabase::database();
        db.close();
        db.setDatabaseName(folder.filePath("live.sqlite"));
        QVERIFY(db.open());
        initializeSchema();
        QVERIFY_THROWS_EXCEPTION(QString, Access::demo(Access::Role::Administrator));
        Access::open();
        Access::setup("tester", "Synthetic fixture 1");
        try
        {
            run("PRAGMA journal_mode=WAL");
            run("INSERT INTO residents(name) VALUES('Alex')");
            service.saveRoom("A", 1);
            checkIn(1, 1);
            recordPayment(1, 1250);
            saveStaff({"Sam", 1, {}, {}});
            saveIncident({1, 1, QDate::currentDate(), "Noise", "Sample", "Open"});
            MainWindow window(false, service);
            bool localHelp = false;
            QTimer::singleShot(0, [&] {
                auto guide = QApplication::activeModalWidget();
                auto topics = guide->findChild<QListWidget *>("helpTopics");
                auto backup = topics->findItems("Backup and restore", Qt::MatchExactly);
                if (!backup.isEmpty())
                {
                    topics->setCurrentItem(backup.first());
                    localHelp = topics->findItems("Demo mode", Qt::MatchExactly).isEmpty() &&
                                guide->findChild<QTextBrowser *>("helpArticle")->toPlainText().contains("unencrypted");
                }
                guide->close();
            });
            window.findChild<QPushButton *>("helpButton")->click();
            QVERIFY(localHelp);
            auto removeAudit = [] {
                run("DROP VIEW active_rooms");
                run("DROP VIEW active_staff");
                run("DROP VIEW active_residents");
                run("DROP TABLE archive");
                run("DROP TABLE payment_dates");
                run("DROP TABLE assignments");
                run("DROP TABLE audit_log");
            };
            removeAudit();
            run("PRAGMA user_version=5");
            auto v5 = folder.filePath("version5.sqlite");
            run("VACUUM INTO ?", {v5});
            initializeSchema();
            QCOMPARE(scalar("SELECT count(*) FROM assignments"), 0);
            removeAudit();
            run("DROP TABLE rent_rates");
            run("PRAGMA user_version=4");
            auto v4 = folder.filePath("version4.sqlite");
            run("VACUUM INTO ?", {v4});
            initializeSchema();
            QCOMPARE(scalar("SELECT count(*) FROM rent_rates"), 0);
            auto removeVersions = [removeAudit] {
                removeAudit();
                run("DROP TABLE rent_rates");
                run("DROP VIEW current_payments");
                run("DROP TABLE payment_versions");
            };
            removeVersions();
            run("PRAGMA user_version=3");
            auto v3 = folder.filePath("version3.sqlite");
            run("VACUUM INTO ?", {v3});
            initializeSchema();
            QCOMPARE(loadPayment(1).details.method, QString("Unspecified"));
            auto removeRoomSettings = [removeVersions] {
                removeVersions();
                run("DROP VIEW room_overview");
                run("DROP TRIGGER enforce_stays_insert");
                run("DROP TRIGGER enforce_stays_update");
                run("DROP TABLE room_settings");
            };
            removeRoomSettings();
            run("PRAGMA user_version=2");
            auto v2 = folder.filePath("version2.sqlite");
            run("VACUUM INTO ?", {v2});
            initializeSchema();
            QCOMPARE(loadRoomProfile(1).occupied, 1);
            removeRoomSettings();
            run("DROP TABLE resident_contacts");
            run("PRAGMA user_version=1");
            auto old = folder.filePath("version1.sqlite");
            run("VACUUM INTO ?", {old});
            initializeSchema();
            QCOMPARE(loadProfile(1).email, QString(""));
            updateProfile(service, loadProfile(1), "Alex", "123", "test@example.org");
            saveRoomSettings(loadRoomProfile(1), "Ground", "In service");
            correctPayment(loadPayment(1), {1500, "Cash", "Rent", "2026-03"}, "Counting error", "2020-03-01");
            saveRate(rateHistory(false, 1), QDate::currentDate(), 40000);
            run("INSERT INTO assignments(stay,staff_id) VALUES(1,1)");
            service.saveResident("Historical");
            Archive::change(Archive::Kind::Resident, 2, "Historical", false);
            Backup::create(path);
            auto undoV5 = Backup::restore(v5);
            QCOMPARE(scalar("SELECT count(*) FROM assignments"), 0);
            QCOMPARE(scalar("SELECT count(*) FROM audit_log WHERE action='Restored backup'"), 1);
            QCOMPARE(scalar("SELECT count(*) FROM archive"), 0);
            Backup::restore(undoV5);
            QCOMPARE(scalar("SELECT resident FROM archive"), 2);
            QCOMPARE(loadPayment(1).paid, QString("2020-03-01"));
            QCOMPARE(scalar("SELECT staff_id FROM assignments WHERE stay=1"), 1);
            QCOMPARE(scalar("SELECT count(*) FROM audit_log WHERE action='Corrected payment' AND actor='tester'"), 1);
            auto undoV4 = Backup::restore(v4);
            QCOMPARE(scalar("SELECT count(*) FROM rent_rates"), 0);
            Backup::restore(undoV4);
            QCOMPARE(scalar("SELECT cents FROM rent_rates"), 40000);
            auto undoV3 = Backup::restore(v3);
            QCOMPARE(loadPayment(1).details.cents, 1250);
            Backup::restore(undoV3);
            QCOMPARE(loadPayment(1).details.cents, 1500);
            QCOMPARE(loadPayment(1).history.size(), 2);
            auto undoV2 = Backup::restore(v2);
            QVERIFY(loadRoomProfile(1).floor.isEmpty());
            Backup::restore(undoV2);
            QCOMPARE(loadRoomProfile(1).floor, QString("Ground"));
            auto undoOld = Backup::restore(old);
            QVERIFY(loadProfile(1).email.isEmpty());
            Backup::restore(undoOld);
            QCOMPARE(loadProfile(1).email, QString("test@example.org"));
            QVERIFY_THROWS_EXCEPTION(QString, Backup::create(path));
            QVERIFY_THROWS_EXCEPTION(QString, Backup::restore(db.databaseName()));
            recordPayment(1, 300);
            checkOut(1);
            QTimer::singleShot(0, [] { qobject_cast<QMessageBox *>(QApplication::activeModalWidget())->reject(); });
            QVERIFY(!confirmRestore(&window, path));
            QCOMPARE(scalar("SELECT sum(cents) FROM payments"), 1550);
            auto safety = Backup::restore(path);
            QVERIFY(QFileInfo::exists(safety));
            QCOMPARE(scalar("SELECT sum(cents) FROM payments"), 1250);
            QCOMPARE(scalar("SELECT free FROM availability"), 0);
            QCOMPARE(scalar("SELECT count(*) FROM incidents"), 1);
            Backup::restore(safety);
            QCOMPARE(scalar("SELECT sum(cents) FROM payments"), 1550);
            QCOMPARE(scalar("SELECT free FROM availability"), 1);
            auto bad = folder.filePath("corrupt.sqlite");
            QFile invalid(bad);
            QVERIFY(invalid.open(QIODevice::WriteOnly));
            invalid.write("invalid file");
            invalid.close();
            QVERIFY_THROWS_EXCEPTION(QString, Backup::restore(bad));
            QVERIFY_THROWS_EXCEPTION(QString, Backup::restore(folder.filePath("missing.sqlite")));
            QVERIFY(!QFileInfo::exists(folder.filePath("missing.sqlite")));
            // Fail after deletion and partial reinsertion to prove full rollback.
            run("CREATE TRIGGER reject_restore BEFORE INSERT ON incidents BEGIN SELECT RAISE(ABORT,'Injected "
                "failure'); END");
            try
            {
                Backup::restore(path);
                QFAIL("Expected the incident trigger to abort the restore");
            }
            catch (const QString &error)
            {
                QVERIFY2(error.contains("Injected failure"), qPrintable(error));
            }
            QCOMPARE(scalar("SELECT sum(cents) FROM payments"), 1550);
            QCOMPARE(scalar("SELECT count(*) FROM incidents"), 1);
            QCOMPARE(QSqlDatabase::connectionNames().size(), 2);
            Access::close();
            Access::open();
            QVERIFY(!Access::needsSetup());
            Access::signIn("tester", "Synthetic fixture 1");
            Access::close();
            QVERIFY(QFile::rename(folder.filePath("accounts.sqlite"), folder.filePath("saved.sqlite")));
            QVERIFY_THROWS_EXCEPTION(QString, Access::open());
        }
        catch (const QString &error)
        {
            QFAIL(qPrintable(error));
        }
        Access::close();
        db.close();
        db.setDatabaseName(":memory:");
        QVERIFY(db.open());
        initializeSchema();
    }
    void competingEditors()
    {
        QTemporaryDir folder;
        QVERIFY(folder.isValid());
        auto db = QSqlDatabase::database();
        db.close();
        db.setDatabaseName(folder.filePath("concurrent.sqlite"));
        QVERIFY(db.open());
        initializeSchema();
        Access::open();
        Access::setup("tester", "Synthetic fixture 2");
        service.saveResident("Alex");
        service.saveRoom("A", 2);
        saveStaff({"Sam", 1, "123", "sam@example.org"});
        saveIncident({1, 1, QDate::currentDate(), "Noise", "Music", "Open"});
        {
            auto other = QSqlDatabase::addDatabase("QSQLITE", "otherEditor");
            other.setDatabaseName(db.databaseName());
            QVERIFY(other.open());
            QSqlQuery remote(other);
            QVERIFY(remote.exec("SELECT name FROM residents WHERE id=1"));
            QVERIFY(remote.next());
            Original<QString> resident{1, remote.value(0).toString()};
            remote.finish();
            QVERIFY(remote.exec("UPDATE residents SET name='Alex Green' WHERE id=1"));
            QVERIFY_THROWS_EXCEPTION(EditConflict, service.saveResident("Alex Blue", resident));
            QCOMPARE(scalar("SELECT count(*) FROM residents WHERE name='Alex Green'"), 1);
            service.saveResident("Alex Smith", Original<QString>{1, "Alex Green"});
            QVERIFY(remote.exec("UPDATE rooms SET number='a' WHERE id=1"));
            QVERIFY_THROWS_EXCEPTION(EditConflict, service.saveRoom("A", 3, Original<Room>{1, {"A", 2}}));
            Original<StaffMember> staff{1, {"Sam", 1, "123", "sam@example.org"}};
            QVERIFY(remote.exec("UPDATE staff SET phone='456' WHERE id=1"));
            QVERIFY_THROWS_EXCEPTION(EditConflict, saveStaff({"Samuel", 1, "123", "sam@example.org"}, staff));
            Original<Incident> incident{1, {1, 1, QDate::currentDate(), "Noise", "Music", "Open"}};
            QVERIFY(remote.exec("UPDATE incidents SET status='Resolved' WHERE id=1"));
            QVERIFY_THROWS_EXCEPTION(EditConflict, saveIncident(incident.value, incident));
            QCOMPARE(scalar("SELECT count(*) FROM incidents WHERE status='Resolved'"), 1);
            QVERIFY(remote.exec("DELETE FROM rooms WHERE id=1"));
            QVERIFY_THROWS_EXCEPTION(EditConflict, service.saveRoom("B", 3, Original<Room>{1, {"a", 2}}));
        }
        QSqlDatabase::removeDatabase("otherEditor");
        Access::close();
        db.close();
        db.setDatabaseName(":memory:");
        QVERIFY(db.open());
        initializeSchema();
    }

    void conflictDialog()
    {
        MainWindow window(true, service);
        auto pages = window.findChild<QStackedWidget *>();
        pages->setCurrentIndex(1);
        auto table = pages->currentWidget()->findChild<QTableView *>();
        auto index = table->model()->index(0, 1);
        int id = index.siblingAtColumn(0).data().toInt();
        bool kept = false;
        QTimer::singleShot(0, [&] {
            auto form = qobject_cast<QDialog *>(QApplication::activeModalWidget());
            auto field = form->findChild<QLineEdit *>();
            field->setText("My draft");
            run("UPDATE residents SET name='Another editor' WHERE id=?", {id});
            auto save = form->findChild<QDialogButtonBox *>()->button(QDialogButtonBox::Save);
            QTimer::singleShot(0, [] {
                auto message = qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
                auto path = qEnvironmentVariable("DORMITORY_FORM_DIR");
                if (!path.isEmpty())
                    message->grab().save(path + "/conflict.png");
                message->defaultButton()->click();
            });
            save->click();
            kept = form->isVisible() && field->text() == "My draft";
            QTimer::singleShot(0, [] {
                auto message = qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
                for (auto button : message->buttons())
                    if (message->buttonRole(button) == QMessageBox::DestructiveRole)
                    {
                        button->click();
                        return;
                    }
            });
            save->click();
        });
        table->activated(index);
        QVERIFY(kept);
        QCOMPARE(scalar("SELECT count(*) FROM residents WHERE name='Another editor'"), 1);
        QCOMPARE(table->model()->index(0, 1).data().toString(), QString("Another editor"));
    }
    void roomRules()
    {
        auto full = loadRoomProfile(2);
        QCOMPARE(full.status, QString("Full"));
        QCOMPARE(full.history.size(), 1);
        QCOMPARE(full.residents.size(), 1);
        QVERIFY_THROWS_EXCEPTION(QString, saveRoomSettings(full, "1", "Maintenance"));
        QVERIFY_THROWS_EXCEPTION(QString, run("UPDATE room_settings SET mode='Maintenance' WHERE room=2"));
        run("DELETE FROM room_settings WHERE room=2");
        QVERIFY_THROWS_EXCEPTION(QString, run("INSERT INTO room_settings(room,mode) VALUES(2,'Out of service')"));
        auto empty = loadRoomProfile(4);
        QCOMPARE(empty.status, QString("Available"));
        saveRoomSettings(empty, " Level B ", "Maintenance");
        auto closed = loadRoomProfile(4);
        QCOMPARE(closed.floor, QString("Level B"));
        QCOMPARE(closed.freeBeds, 0);
        QCOMPARE(scalar("SELECT sum(occupied) FROM room_overview"), 3);
        QCOMPARE(scalar("SELECT sum(free) FROM room_overview"), 3);
        QVERIFY_THROWS_EXCEPTION(EditConflict, saveRoomSettings(empty, "3", "In service"));
        QVERIFY_THROWS_EXCEPTION(QString, checkIn(4, 4));
        QVERIFY_THROWS_EXCEPTION(QString, run("UPDATE stays SET room=4 WHERE resident=1"));
        QVERIFY_THROWS_EXCEPTION(QString, run("UPDATE stays SET room=4,departure=NULL WHERE resident=5"));
        auto alex = loadProfile(1);
        QVERIFY_THROWS_EXCEPTION(QString, moveResident(alex, 4));
        QCOMPARE(loadProfile(1).stayId, alex.stayId);
        saveRoomSettings(closed, "2", "Out of service");
        QVERIFY_THROWS_EXCEPTION(QString, checkIn(4, 4));
        saveRoomSettings(loadRoomProfile(4), "", "In service");
        auto before = loadRoomProfile(4);
        checkIn(4, 4);
        QVERIFY_THROWS_EXCEPTION(QString, saveRoomSettings(before, "2", "Maintenance"));
        QCOMPARE(loadRoomProfile(4).freeBeds, 1);
    }
    void roomWindow()
    {
        MainWindow window(true, service);
        auto tabs = window.findChild<QStackedWidget *>();
        tabs->setCurrentIndex(Rooms);
        auto table = tabs->currentWidget()->findChild<QTableView *>();
        table->selectRow(1);
        for (auto button : window.findChildren<QPushButton *>())
        {
            if (button->text() != "View room")
                continue;
            QVERIFY(button->isEnabled());
            bool locked = false;
            QTimer::singleShot(0, [&] {
                auto form = QApplication::activeModalWidget();
                locked = !form->findChild<QComboBox *>()->isEnabled();
                auto path = qEnvironmentVariable("DORMITORY_FORM_DIR");
                if (!path.isEmpty())
                    form->grab().save(path + "/room.png");
                form->close();
            });
            button->click();
            QVERIFY(locked);
            table->selectRow(3);
            QTimer::singleShot(0, [] {
                auto form = QApplication::activeModalWidget();
                form->findChild<QComboBox *>()->setCurrentText("Maintenance");
                form->findChild<QDialogButtonBox *>()->button(QDialogButtonBox::Save)->click();
            });
            button->click();
            QCOMPARE(loadRoomProfile(4).status, QString("Maintenance"));
            QCOMPARE(table->model()->index(3, 3).data().toInt(), 0);
            QCOMPARE(window.findChild<QProgressBar *>()->value(), 50);
            return;
        }
        QFAIL("Missing room action");
    }
    void profileData()
    {
        recordPayment(1, 111);
        saveIncident({1, 1, QDate::currentDate(), "Other", "Second", "Resolved"});
        auto alex = loadProfile(1);
        QCOMPARE(alex.totalCents, 32111);
        QCOMPARE(alex.incidentCount, 2);
        QCOMPARE(alex.openCount, 1);
        QVERIFY(!loadProfile(5).stayId);
        QVERIFY_THROWS_EXCEPTION(QString, updateProfile(service, alex, "Alex", "invalid", "bad"));
        updateProfile(service, alex, "Alex", "12345", "test@example.org");
        QCOMPARE(loadProfile(1).phone, QString("12345"));
        QVERIFY_THROWS_EXCEPTION(EditConflict, updateProfile(service, alex, "Old", "123", ""));
        auto current = loadProfile(1);
        run("UPDATE resident_contacts SET phone='999' WHERE resident=1");
        QVERIFY_THROWS_EXCEPTION(EditConflict, updateProfile(service, current, "Stale", "321", ""));
        QCOMPARE(loadProfile(1).name, QString("Alex"));
    }
    void relocation()
    {
        auto resident = loadProfile(1);
        QVERIFY_THROWS_EXCEPTION(QString, moveResident(resident, 2));
        QCOMPARE(loadProfile(1).stayId, resident.stayId);
        QVERIFY_THROWS_EXCEPTION(QString, moveResident(resident, 1));
        moveResident(resident, 4);
        QCOMPARE(loadProfile(1).roomId, 4);
        QCOMPARE(scalar("SELECT count(*) FROM stays WHERE resident=1 AND departure IS NOT NULL"), 1);
        QCOMPARE(scalar("SELECT free FROM availability WHERE id=1"), 2);
        QVERIFY_THROWS_EXCEPTION(QString, moveResident(resident, 3));
        QCOMPARE(loadProfile(1).roomId, 4);
    }
    void profileWindow()
    {
        MainWindow window(true, service);
        auto tabs = window.findChild<QStackedWidget *>();
        tabs->setCurrentIndex(Residents);
        auto table = tabs->currentWidget()->findChild<QTableView *>();
        table->selectRow(0);
        for (auto button : window.findChildren<QPushButton *>())
        {
            if (button->text() != "View profile")
                continue;
            QVERIFY(button->isEnabled());
            bool displayed = false;
            QTimer::singleShot(0, [&] {
                auto form = qobject_cast<QDialog *>(QApplication::activeModalWidget());
                displayed = form->findChild<QListWidget *>() != nullptr;
                auto path = qEnvironmentVariable("DORMITORY_FORM_DIR");
                if (!path.isEmpty())
                    form->grab().save(path + "/profile.png");
                QTimer::singleShot(0, [] {
                    auto picker = QApplication::activeModalWidget();
                    auto rooms = picker->findChild<QComboBox *>();
                    rooms->setCurrentIndex(rooms->findData(4));
                    picker->findChild<QPushButton *>("primary")->click();
                });
                form->findChild<QPushButton *>("moveRoom")->click();
                QTimer::singleShot(0, [] { qobject_cast<QDialog *>(QApplication::activeModalWidget())->reject(); });
            });
            button->click();
            QVERIFY(displayed);
            QCOMPARE(loadProfile(1).roomId, 4);
            QCOMPARE(table->model()->index(0, 2).data().toString(), QString("B-202"));
            return;
        }
        QFAIL("Profile action missing");
    }
    void archiveRules()
    {
        using Archive::Kind;
        QVERIFY_THROWS_EXCEPTION(QString, Archive::change(Kind::Room, 1, "A-101", false));
        QVERIFY_THROWS_EXCEPTION(QString, Archive::change(Kind::Resident, 3, "Sam Rivera", false));
        QVERIFY_THROWS_EXCEPTION(QString, Archive::change(Kind::Staff, 2, "Jonas Meyer", false));
        checkOut(2);
        QVERIFY_THROWS_EXCEPTION(QString, Archive::change(Kind::Resident, 1, "Alex Winter", false));
        QVERIFY_THROWS_EXCEPTION(QString, Archive::change(Kind::Resident, 5, "Old name", false));
        QCOMPARE(scalar("SELECT count(*) FROM archive"), 0);
        auto oldRate = rateHistory(false, 4);
        Archive::change(Kind::Room, 4, "B-202", false);
        QCOMPARE(loadDashboard(QDate::currentDate()).rooms, 3);
        QVERIFY_THROWS_EXCEPTION(QString, checkIn(4, 4));
        QVERIFY_THROWS_EXCEPTION(QString, saveRate(oldRate, QDate::currentDate(), 100));
        QVERIFY_THROWS_EXCEPTION(QString, service.saveRoom("B-202", 1));
        Archive::change(Kind::Resident, 5, "Noah Bell", false);
        QCOMPARE(scalar("SELECT count(*) FROM active_residents"), 4);
        QCOMPARE(scalar("SELECT count(*) FROM current_payments WHERE resident=5"), 5);
        QCOMPARE(scalar("SELECT count(*) FROM stays WHERE resident=5"), 1);
        QVERIFY_THROWS_EXCEPTION(QString, recordPayment(5, 100));
        QVERIFY_THROWS_EXCEPTION(QString, checkIn(5, 1));
        QVERIFY_THROWS_EXCEPTION(QString, service.saveResident("New", Original<QString>{5, "Noah Bell"}));
        Archive::change(Kind::Staff, 1, "Eva Becker", false);
        QComboBox staff;
        populateResponsibleStaff(staff);
        QCOMPARE(staff.findData(1), -1);
        QCOMPARE(scalar("SELECT count(*) FROM assignments WHERE staff_id=1"), 12);
        QVERIFY_THROWS_EXCEPTION(QString, recordPayment(4, PaymentDetails{100}, 1));
        QVERIFY_THROWS_EXCEPTION(QString, checkIn(4, 1, 1));
        QVERIFY_THROWS_EXCEPTION(QString, saveIncident({4, 1, QDate::currentDate(), "Noise", "Sample", "Open"}));
        Access::demo(Access::Role::Technician);
        QVERIFY_THROWS_EXCEPTION(QString, Archive::entries(Kind::Resident));
        QVERIFY_THROWS_EXCEPTION(QString, Archive::change(Kind::Room, 4, "B-202", true));
        Access::demo(Access::Role::Administrator);
        run("CREATE TRIGGER reject_archive_log BEFORE INSERT ON audit_log BEGIN SELECT RAISE(ABORT,'Test'); END");
        QVERIFY_THROWS_EXCEPTION(QString, Archive::change(Kind::Room, 4, "B-202", true));
        QCOMPARE(scalar("SELECT count(*) FROM archive"), 3);
        run("DROP TRIGGER reject_archive_log");
        Archive::change(Kind::Room, 4, "B-202", true);
        Archive::change(Kind::Resident, 5, "Noah Bell", true);
        Archive::change(Kind::Staff, 1, "Eva Becker", true);
        QCOMPARE(scalar("SELECT count(*) FROM audit_log WHERE action IN ('Archived','Restored')"), 6);
        checkIn(5, 4, 1);
        recordPayment(5, 100);
    }
    void archiveDialog()
    {
        MainWindow window(true, service);
        auto tabs = window.findChild<QStackedWidget *>();
        tabs->setCurrentIndex(Residents);
        auto table = tabs->currentWidget()->findChild<QTableView *>();
        auto archive = window.findChild<QPushButton *>("archiveSelected");
        auto archived = window.findChild<QPushButton *>("archivedRecords");
        QVERIFY(archive && archived);
        window.setAttribute(Qt::WA_DontShowOnScreen);
        window.show();
        for (int i = 0; i < table->model()->rowCount(); ++i)
            if (table->model()->index(i, 0).data().toInt() == 5)
                table->selectRow(i);
        QVERIFY(archive->isEnabled());
        QTimer::singleShot(0, [] { QApplication::activeModalWidget()->close(); });
        archive->click();
        QCOMPARE(table->model()->rowCount(), 5);
        QTimer::singleShot(0, [] {
            auto box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
            for (auto button : box->buttons())
                if (box->buttonRole(button) == QMessageBox::AcceptRole)
                {
                    button->click();
                    return;
                }
            box->reject();
        });
        archive->click();
        QCOMPARE(table->model()->rowCount(), 4);
        QTimer::singleShot(0, [] {
            auto dialog = QApplication::activeModalWidget();
            auto search = dialog->findChild<QLineEdit *>();
            search->setText("Noah");
            dialog->findChild<QTableView *>()->selectRow(0);
            auto path = qEnvironmentVariable("DORMITORY_FORM_DIR");
            if (!path.isEmpty())
                dialog->grab().save(path + "/archive.png");
            auto restore = dialog->findChild<QPushButton *>("primary");
            if (restore->isEnabled())
                restore->click();
            else
                dialog->close();
        });
        archived->click();
        QCOMPARE(table->model()->rowCount(), 5);
        QCOMPARE(scalar("SELECT count(*) FROM archive"), 0);
    }
    void paymentDates()
    {
        auto original = loadPayment(1);
        auto data = original.details;
        auto today = QDate::currentDate();
        auto prior = today.addMonths(-1).toString(Qt::ISODate);
        QVERIFY_THROWS_EXCEPTION(QString,
                                 correctPayment(original, data, "Future", today.addDays(1).toString(Qt::ISODate)));
        QVERIFY_THROWS_EXCEPTION(QString, correctPayment(original, data, "Invalid", "2023-02-29"));
        correctPayment(original, data, "Receipt date", prior);
        auto changed = loadPayment(1);
        QCOMPARE(changed.paid, prior);
        QCOMPARE(changed.details.period, data.period);
        QCOMPARE(rentBalances(today, 1).first().paid, data.cents);
        QVERIFY(changed.history.last().contains(original.paid));
        QVERIFY(changed.history.first().contains(prior));
        QVERIFY_THROWS_EXCEPTION(QString, correctPayment(original, data, "Stale", prior));
        data.cents += 100;
        correctPayment(changed, data, "Amount");
        QCOMPARE(loadPayment(1).paid, prior);
        QCOMPARE(scalar("SELECT count(*) FROM current_payments WHERE id=1 AND paid='" + prior + "'"), 1);
        QCOMPARE(scalar("SELECT count(*) FROM payments WHERE id=1 AND paid=date('now','localtime')"), 1);
    }
    void stayDateRules()
    {
        run("INSERT INTO stays(id,resident,room,arrival,departure) "
            "VALUES(20,4,4,'2020-01-01','2020-01-11'),(21,4,1,'2020-01-15','2020-01-17')");
        auto old = loadStayDates(20);
        auto end = QDate(2020, 1, 15);
        saveRate(rateHistory(false, 4), old.arrival, 31000);
        saveRate(rateHistory(false, 1), old.arrival, 31000);
        QVERIFY_THROWS_EXCEPTION(QString, previewDates(old, old.arrival, end.addDays(1)));
        QVERIFY_THROWS_EXCEPTION(QString, previewDates(old, old.arrival, QDate()));
        QVERIFY_THROWS_EXCEPTION(QString, previewDates(old, end, old.departure));
        QVERIFY_THROWS_EXCEPTION(QString, previewDates(old, old.arrival, QDate::currentDate().addDays(1)));
        auto preview = previewDates(old, old.arrival, end);
        QVERIFY(preview.last().contains("-120.00  ->  -160.00"));
        QCOMPARE(rentBalances(old.arrival, 4).first().balance().value(), -12000);
        RentBalance sample{1, "Example", 100, {}, {}, {}};
        QVERIFY(!sample.balance());
        sample.charge = 100;
        QCOMPARE(sample.balance().value(), 0);
        sample.charge = 50;
        QCOMPARE(sample.balance().value(), 50);
        QCOMPARE(loadStayDates(20).departure, old.departure);
        QCOMPARE(scalar("SELECT count(*) FROM audit_log WHERE action='Corrected dates'"), 0);
        saveRate(rateHistory(false, 4), old.arrival, 62000);
        QVERIFY_THROWS_EXCEPTION(QString, correctDates(old, old.arrival, end, preview));
        QCOMPARE(loadStayDates(20).departure, old.departure);
        preview = previewDates(old, old.arrival, end);
        run("INSERT INTO stays(resident,room,arrival,departure) "
            "VALUES(1,4,'2020-01-11','2020-01-14'),(2,4,'2020-01-13','2020-01-14')");
        QVERIFY_THROWS_EXCEPTION(QString, correctDates(old, old.arrival, end, preview));
        run("UPDATE stays SET departure='2020-01-13' WHERE room=4 AND resident=1");
        correctDates(old, old.arrival, end, preview);
        QCOMPARE(loadStayDates(20).departure, end);
        QVERIFY_THROWS_EXCEPTION(QString, correctDates(old, old.arrival, end, preview));
        QCOMPARE(scalar("SELECT count(*) FROM audit_log WHERE action='Corrected dates'"), 1);
        auto active = loadStayDates(2);
        auto start = active.arrival.addDays(-1);
        auto months = previewDates(active, start, {});
        correctDates(active, start, {}, months);
        QVERIFY(!loadStayDates(2).departure.isValid());
        Access::demo(Access::Role::Accountant);
        QVERIFY_THROWS_EXCEPTION(QString, previewDates(old, old.arrival, end));
        QVERIFY_THROWS_EXCEPTION(QString, loadStayDates(2));
    }
    void stayDateDialog()
    {
        auto old = loadStayDates(1);
        MainWindow window(true, service);
        bool invalidated = false;
        QTimer::singleShot(0, [&] {
            auto form = QApplication::activeModalWidget();
            auto arrival = form->findChild<QDateEdit *>("arrival");
            auto preview = form->findChild<QPushButton *>("previewDates");
            auto save = form->findChild<QPushButton *>("primary");
            arrival->setDate(old.arrival.addDays(1));
            preview->click();
            auto path = qEnvironmentVariable("DORMITORY_FORM_DIR");
            if (!path.isEmpty())
                form->grab().save(path + "/dates.png");
            arrival->setDate(old.arrival.addDays(2));
            invalidated = !save->isEnabled();
            preview->click();
            if (save->isEnabled())
                save->click();
            else
                form->close();
        });
        QVERIFY(showStayDates(&window, 1));
        QVERIFY(invalidated);
        QCOMPARE(loadStayDates(1).arrival, old.arrival.addDays(2));
    }
    void auditTrail()
    {
        using Access::Role;
        checkIn(4, 4, 1);
        auto stay = loadProfile(4).stayId;
        checkOut(stay);
        Access::demo(Role::Accountant);
        recordPayment(4, {35000, "Cash", "Rent", "2026-03"}, 2);
        auto payment = loadPayment(scalar("SELECT max(id) FROM payments"));
        correctPayment(payment, {30000, "Cash", "Rent", "2026-03"}, "Counting error");
        saveRate(rateHistory(false, 4), QDate::currentDate(), 31000);
        QVERIFY_THROWS_EXCEPTION(QString, Audit::events());
        Access::demo(Role::Administrator);
        QCOMPARE(scalar("SELECT count(*) FROM audit_log WHERE role='Accountant' AND actor='Demo'"), 3);
        QCOMPARE(
            scalar("SELECT count(*) FROM audit_log WHERE action='Recorded payment' AND responsible='Jonas Meyer (#2)'"),
            1);
        QCOMPARE(scalar("SELECT count(*) FROM audit_log WHERE action='Checked in' AND responsible='Eva Becker (#1)'"),
                 1);
        auto rows = scalar("SELECT count(*) FROM audit_log");
        auto count = scalar("SELECT count(*) FROM payments");
        QVERIFY_THROWS_EXCEPTION(QString, recordPayment(4, PaymentDetails{100}, 99999));
        QCOMPARE(scalar("SELECT count(*) FROM payments"), count);
        run("CREATE TRIGGER fail_log BEFORE INSERT ON audit_log BEGIN SELECT RAISE(ABORT,'Injected log failure'); END");
        QVERIFY_THROWS_EXCEPTION(QString, checkIn(4, 4, 1));
        QVERIFY_THROWS_EXCEPTION(QString, recordPayment(4, 100));
        QVERIFY_THROWS_EXCEPTION(QString, correctPayment(loadPayment(payment.id), {123}, "Rollback"));
        QVERIFY_THROWS_EXCEPTION(QString, saveRate(rateHistory(false, 4), QDate::currentDate(), 1));
        run("DROP TRIGGER fail_log");
        QVERIFY(!loadProfile(4).stayId);
        QCOMPARE(loadPayment(payment.id).revision, 1);
        QCOMPARE(scalar("SELECT count(*) FROM payments"), count);
        QCOMPARE(scalar("SELECT count(*) FROM rent_rates WHERE cents=1"), 0);
        auto alex = loadProfile(1);
        QVERIFY_THROWS_EXCEPTION(QString, moveResident(alex, 2, 2));
        QCOMPARE(scalar("SELECT count(*) FROM audit_log"), rows);
        moveResident(alex, 4, 1);
        QCOMPARE(scalar("SELECT count(*) FROM audit_log WHERE action='Moved resident'"), 1);
        MainWindow window(true, service);
        for (auto button : window.findChildren<QPushButton *>())
        {
            if (button->text() != "Activity log")
                continue;
            int matches = -1;
            QTimer::singleShot(0, [&] {
                auto form = QApplication::activeModalWidget();
                auto path = qEnvironmentVariable("DORMITORY_FORM_DIR");
                if (!path.isEmpty())
                    form->grab().save(path + "/audit.png");
                form->findChild<QLineEdit *>()->setText("Accountant");
                matches = form->findChild<QTableView *>()->model()->rowCount();
                form->close();
            });
            button->click();
            QCOMPARE(matches, 3);
            return;
        }
        QFAIL("Missing activity log");
    }
    void dashboardMetrics()
    {
        const auto today = QDate::currentDate();
        auto data = loadDashboard(today);
        QCOMPARE(data.receipts.front(), 40000);
        QCOMPARE(data.receipts.back(), 102550);
        QCOMPARE(data.debtors, 1);
        QCOMPARE(data.outstanding, 3500);
        QCOMPARE(data.open, 1);
        QCOMPARE(data.inReview, 1);
        QCOMPARE(data.maintenance, 0);
        saveRoomSettings(loadRoomProfile(4), "2", "Maintenance");
        auto period = today.toString("yyyy-MM");
        correctPayment(loadPayment(3), {33000, "Cash", "Rent", period}, "Paid in full");
        recordPayment(1, {10000, "Card", "Deposit", period});
        data = loadDashboard(today);
        QCOMPARE(data.maintenance, 1);
        QCOMPARE(data.freeBeds, 3);
        QCOMPARE(data.receipts.back(), 116050);
        QCOMPARE(data.debtors, 0);
        QVERIFY(data.recent.first().contains("Deposit"));
        run("DELETE FROM rent_rates WHERE room=1");
        QCOMPARE(loadDashboard(today).missingCharges, 1);
        run("DELETE FROM payments");
        run("INSERT INTO payments(resident,paid,cents) VALUES(1,'2024-07-31',900),(1,'2024-08-01',10),"
            "(1,'2024-12-31',20),(2,'2025-01-03',30),(2,'2025-01-04',80)");
        auto history = loadDashboard(QDate(2025, 1, 3));
        QCOMPARE(history.receipts[0], 10);
        QCOMPARE(history.receipts[1], 0);
        QCOMPARE(history.receipts[4], 20);
        QCOMPARE(history.receipts[5], 30);
    }
    void dashboardNavigation()
    {
        MainWindow window(true, service);
        auto tabs = window.findChild<QStackedWidget *>();
        auto click = [&](QString name, Section target) {
            tabs->setCurrentIndex(Overview);
            auto button = tabs->currentWidget()->findChild<QPushButton *>(name);
            QVERIFY(button);
            button->click();
            QCOMPARE(tabs->currentIndex(), int(target));
        };
        click("receiptsCard", Payments);
        click("maintenanceCard", Rooms);
        click("incidentsCard", Incidents);
        click("rentCard", Rent);
        auto month = tabs->currentWidget()->findChild<QDateEdit *>();
        month->setDate(QDate::currentDate().addMonths(-1));
        click("rentCard", Rent);
        QCOMPARE(month->date(), QDate::currentDate());
        saveRate(rateHistory(false, 1), QDate::currentDate(), 35000);
        tabs->setCurrentIndex(Overview);
        QVERIFY(tabs->currentWidget()->findChild<QPushButton *>("rentCard")->accessibleName().contains("65.00"));
    }
    void emptyDashboard()
    {
        run("DELETE FROM incidents");
        run("DELETE FROM payments");
        run("DELETE FROM stays");
        run("DELETE FROM residents");
        run("DELETE FROM rooms");
        MainWindow window(true, service);
        QCOMPARE(window.findChild<QProgressBar *>()->value(), 0);
    }
};
QTEST_MAIN(Workflow)
#include "tests.moc"
