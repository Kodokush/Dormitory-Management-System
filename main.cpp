#include "access.h"
#include "accountui.h"
#include "services.h"
#include "storage.h"
#include "views.h"
#include "version.h"
#include <QApplication>
#include <QMessageBox>
#include <QTimer>
#include <memory>

int main(int argc, char **argv)
{
    QApplication app(argc, argv);
    app.setApplicationVersion(appVersion);
    try
    {
        const bool demo = app.arguments().contains("--demo");
        openStorage(demo);
        SqlDirectoryRepository repository;
        DirectoryService service(repository);
        if (demo)
            Access::demo(Access::Role::Administrator);
        else
            Access::open();
        app.setQuitOnLastWindowClosed(false);
        bool first = true;
        while ((demo && first) || login(demo))
        {
            first = false;
            std::unique_ptr<QWidget> window;
            if (Access::current().role == Access::Role::Administrator)
                window = std::make_unique<MainWindow>(demo, service);
            else
                window.reset(roleWindow(demo));
            QTimer check;
            if (!demo)
            {
                QObject::connect(&check, &QTimer::timeout, window.get(), [&] {
                    try
                    {
                        Access::current();
                    }
                    catch (const QString &)
                    {
                        check.stop();
                        window->setProperty("switchSession", true);
                        app.exit(0);
                    }
                });
                check.start(15000);
            }
            window->show();
            if (demo && app.arguments().contains("--smoke-test"))
                QTimer::singleShot(300, &app, &QCoreApplication::quit);
            auto connection = QObject::connect(&app, &QGuiApplication::lastWindowClosed, &app, &QCoreApplication::quit);
            app.exec();
            QObject::disconnect(connection);
            Access::signOut();
            if (!window->property("switchSession").toBool())
                break;
        }
        Access::close();
        return 0;
    }
    catch (const QString &error)
    {
        QMessageBox::critical(nullptr, "Startup failed", error);
        return 1;
    }
}
