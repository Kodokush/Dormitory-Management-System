#include "help.h"
#include "storage.h"
#include "version.h"
#include <QtWidgets>

namespace
{
using Access::Role;

void showAbout(QWidget *parent, bool demo)
{
    auto q = run("SELECT sqlite_version()");
    if (!q.next())
        throw QString("Cannot read the SQLite version.");
    auto sqlite = q.value(0).toString();
    q.finish();
    QDialog about(parent);
    about.setWindowTitle("About Dormitory Manager");
    QVBoxLayout layout(&about);
    layout.setContentsMargins(26, 24, 26, 22);
    layout.setSpacing(14);
    auto title = new QLabel("Dormitory Manager");
    title->setObjectName("heading");
    layout.addWidget(title);
    auto version = new QLabel(QString("Version %1").arg(appVersion));
    version->setObjectName("appVersion");
    layout.addWidget(version);
    layout.addWidget(new QLabel("Desktop tools for student housing, rent and incident records."));
    auto info = new QLabel(QString("C++17    /    Qt %1    /    SQLite %2").arg(qVersion(), sqlite));
    info->setTextInteractionFlags(Qt::TextSelectableByMouse);
    layout.addWidget(info);
    layout.addWidget(new QLabel(demo ? "Demo mode    /    Changes expire on exit"
                                     : "Local mode    /    Records are saved on this computer"));
    QDialogButtonBox buttons(QDialogButtonBox::Close);
    QObject::connect(&buttons, &QDialogButtonBox::rejected, &about, &QDialog::reject);
    layout.addWidget(&buttons);
    about.exec();
}

QString topic(Section section, Role role)
{
    if (section == Overview)
        return "Dashboard";
    if (section == Rent)
        return "Rent balances";
    if (section == Rooms && role == Role::Technician)
        return "Room service";
    return tableDefinitions().at(section).title;
}

void showHelp(QWidget *parent, Role role, bool demo, Section section)
{
    QFile guide(":/docs/GUIDE.md");
    if (!guide.open(QIODevice::ReadOnly | QIODevice::Text))
        throw guide.errorString();
    QMap<QString, QString> articles;
    for (const auto &part : QString::fromUtf8(guide.readAll()).split("\n## ").mid(1))
    {
        auto title = part.section('\n', 0, 0).trimmed();
        articles.insert(title, part.section('\n', 1).trimmed());
    }
    const auto initial = topic(section, role);
    QStringList topics;
    if (role == Role::Administrator)
    {
        for (auto page : {Overview, Rooms, Residents, Stays, Payments, Rent, Staff, Incidents})
            topics << topic(page, role);
        topics << "Archive and history";
        if (!demo)
            topics << "Backup and restore";
    }
    else if (role == Role::Accountant)
        topics << "Payments" << "Rent balances";
    else
        topics << initial;
    topics << "Search and sort";
    if (demo)
        topics << "Demo mode";

    QDialog dialog(parent);
    dialog.setWindowTitle("Dormitory Manager Help");
    dialog.resize(830, 570);
    QVBoxLayout layout(&dialog);
    layout.setContentsMargins(22, 20, 22, 18);
    layout.setSpacing(12);
    auto header = new QHBoxLayout;
    auto title = new QLabel("Help");
    title->setObjectName("heading");
    header->addWidget(title, 1);
    header->addWidget(new QLabel(Access::label(role) + "    /    Offline guide"));
    layout.addLayout(header);
    QLineEdit search;
    search.setPlaceholderText("Search topics and instructions");
    search.setClearButtonEnabled(true);
    layout.addWidget(&search);
    auto row = new QHBoxLayout;
    row->setSpacing(14);
    layout.addLayout(row, 1);
    QListWidget list;
    list.setObjectName("helpTopics");
    list.setAccessibleName("Help topics");
    list.setFixedWidth(208);
    QTextBrowser body;
    body.setObjectName("helpArticle");
    body.setOpenLinks(false);
    body.document()->setDocumentMargin(18);
    row->addWidget(&list);
    row->addWidget(&body, 1);
    QObject::connect(&list, &QListWidget::currentTextChanged, &dialog, [&](const QString &name) {
        body.setMarkdown("## " + name + "\n\n" + articles.value(name));
        body.moveCursor(QTextCursor::Start);
    });
    auto filter = [&] {
        list.clear();
        const auto text = search.text().trimmed();
        for (const auto &name : topics)
            if (name.contains(text, Qt::CaseInsensitive) || articles.value(name).contains(text, Qt::CaseInsensitive))
                list.addItem(name);
        if (!list.count())
        {
            body.setPlainText("No matching topics. Try another word or clear the search.");
            return;
        }
        auto matches = list.findItems(initial, Qt::MatchExactly);
        list.setCurrentRow(matches.isEmpty() ? 0 : list.row(matches.first()));
    };
    QObject::connect(&search, &QLineEdit::textChanged, &dialog, filter);
    filter();
    QDialogButtonBox buttons(QDialogButtonBox::Close);
    auto about = buttons.addButton("About", QDialogButtonBox::HelpRole);
    about->setObjectName("about");
    about->setAutoDefault(false);
    QObject::connect(about, &QPushButton::clicked, &dialog, [&] {
        try
        {
            showAbout(&dialog, demo);
        }
        catch (const QString &error)
        {
            QMessageBox::warning(&dialog, "About", error);
        }
    });
    QObject::connect(&buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    layout.addWidget(&buttons);
    dialog.exec();
}
} // namespace

QPushButton *helpButton(QWidget *parent, Role role, bool demo, std::function<Section()> current)
{
    auto button = new QPushButton("Help    F1", parent);
    button->setObjectName("helpButton");
    button->setShortcut(QKeySequence(Qt::Key_F1));
    QObject::connect(button, &QPushButton::clicked, parent, [=] {
        try
        {
            showHelp(parent, role, demo, current());
        }
        catch (const QString &error)
        {
            QMessageBox::warning(parent, "Cannot open help", error);
        }
    });
    return button;
}
