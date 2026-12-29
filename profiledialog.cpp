#include "profiledialog.h"
#include "access.h"
#include "forms.h"
#include "residentprofile.h"
#include "roomprofile.h"
#include "services.h"
#include "storage.h"
#include <QtWidgets>

namespace
{
QLabel *label(const QString &text, const QString &style = {})
{
    auto result = new QLabel;
    result->setTextFormat(Qt::PlainText);
    result->setText(text);
    result->setWordWrap(true);
    result->setObjectName(style);
    return result;
}

bool editProfile(QWidget *parent, DirectoryService &service, const ResidentProfile &data)
{
    QDialog dialog(parent);
    dialog.setWindowTitle("Edit profile");
    QFormLayout form(&dialog);
    QLineEdit name(data.name), phone(data.phone), email(data.email);
    name.setMinimumWidth(310);
    phone.setPlaceholderText("Optional");
    email.setPlaceholderText("Optional");
    form.addRow("Full name", &name);
    form.addRow("Phone", &phone);
    form.addRow("Email", &email);
    QDialogButtonBox buttons(QDialogButtonBox::Save | QDialogButtonBox::Cancel);
    form.addRow(&buttons);
    QObject::connect(&buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    QObject::connect(&buttons, &QDialogButtonBox::accepted, &dialog, [&] {
        try
        {
            updateProfile(service, data, name.text(), phone.text(), email.text());
            dialog.accept();
        }
        catch (const EditConflict &)
        {
            QMessageBox::warning(&dialog, "Record changed",
                                 "Your changes were not saved. Copy your draft and reopen the profile.");
        }
        catch (const QString &error)
        {
            QMessageBox::warning(&dialog, "Cannot save", error);
        }
    });
    return dialog.exec() == QDialog::Accepted;
}

bool chooseRoom(QWidget *parent, const ResidentProfile &data)
{
    QDialog dialog(parent);
    dialog.setWindowTitle("Move room");
    QVBoxLayout layout(&dialog);
    layout.addWidget(
        label(QString("Move %1 (#%2) from room %3 today").arg(data.name).arg(data.id).arg(data.room), "section"));
    QComboBox rooms;
    auto q = run("SELECT id,number,free FROM active_rooms WHERE free>0 AND id<>? ORDER BY number", {data.roomId});
    while (q.next())
        rooms.addItem(QString("%1   /   %2 beds free").arg(q.value(1).toString(), q.value(2).toString()), q.value(0));
    if (!rooms.count())
    {
        QMessageBox::information(parent, "Move room", "No other rooms have available beds.");
        return false;
    }
    rooms.setPlaceholderText("Select destination room");
    rooms.setAccessibleName("Destination room");
    rooms.setCurrentIndex(-1);
    layout.addWidget(&rooms);
    QComboBox staff;
    populateResponsibleStaff(staff);
    layout.addWidget(label("Responsible staff"));
    layout.addWidget(&staff);
    QDialogButtonBox buttons(QDialogButtonBox::Cancel);
    auto submit = buttons.addButton("Confirm move", QDialogButtonBox::AcceptRole);
    submit->setObjectName("primary");
    submit->setEnabled(false);
    layout.addWidget(&buttons);
    QObject::connect(&rooms, &QComboBox::currentIndexChanged, submit,
                     [submit](int index) { submit->setEnabled(index >= 0); });
    QObject::connect(&buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    QObject::connect(&buttons, &QDialogButtonBox::accepted, &dialog, [&] {
        try
        {
            moveResident(data, rooms.currentData().toInt(), staff.currentData().toInt());
            dialog.accept();
        }
        catch (const QString &error)
        {
            QMessageBox::warning(&dialog, "Cannot move", error);
        }
    });
    return dialog.exec() == QDialog::Accepted;
}
} // namespace

bool showResidentProfile(QWidget *parent, DirectoryService &service, int id)
{
    bool changed = false;
    for (;;)
    {
        ResidentProfile data;
        try
        {
            data = loadProfile(id);
        }
        catch (const QString &error)
        {
            QMessageBox::warning(parent, "Cannot load profile", error);
            return changed;
        }
        QDialog dialog(parent);
        dialog.setWindowTitle("Resident profile");
        dialog.resize(700, 500);
        auto layout = new QVBoxLayout(&dialog);
        layout->setContentsMargins(24, 22, 24, 22);
        layout->setSpacing(14);
        auto header = new QHBoxLayout;
        layout->addLayout(header);
        header->addWidget(label(data.name, "heading"), 1);
        header->addWidget(label(QString("Resident #%1").arg(id)));
        auto contact = new QFormLayout;
        contact->addRow("Phone", label(data.phone.isEmpty() ? "Not provided" : data.phone));
        contact->addRow("Email", label(data.email.isEmpty() ? "Not provided" : data.email));
        layout->addLayout(contact);
        auto cards = new QHBoxLayout;
        layout->addLayout(cards);
        auto card = [&](QString title, QString value, QString description) {
            auto panel = new QFrame;
            panel->setObjectName("panel");
            auto box = new QVBoxLayout(panel);
            box->setContentsMargins(14, 14, 14, 14);
            box->addWidget(label(title));
            box->addWidget(label(value, "metric"));
            auto note = label(description);
            note->setMinimumHeight(2 * note->fontMetrics().lineSpacing() + 4);
            note->setAlignment(Qt::AlignLeft | Qt::AlignTop);
            box->addWidget(note);
            cards->addWidget(panel, 1);
        };
        card("Current room", data.stayId ? data.room : "Unassigned",
             data.stayId ? QString("Since %1\nDays in room: %2").arg(data.arrival).arg(data.days) : "No active stay");
        card("Payments (EUR)",
             QString("%1.%2").arg(data.totalCents / 100).arg(data.totalCents % 100, 2, 10, QChar('0')),
             data.lastPayment.isEmpty() ? "No payments" : "Last: " + data.lastPayment);
        card("Incidents", QString::number(data.incidentCount), QString("%1 unresolved").arg(data.openCount));
        layout->addWidget(label("Incident history", "section"));
        auto list = new QListWidget;
        list->setWordWrap(true);
        list->setAccessibleName("Incident history");
        layout->addWidget(list, 1);
        try
        {
            auto q = run("SELECT occurred,category,status,details FROM incidents WHERE resident_id=? ORDER BY occurred "
                         "DESC,id DESC",
                         {id});
            while (q.next())
                list->addItem(QString("%1    /    %2    /    %3\n%4")
                                  .arg(q.value(0).toString(), q.value(1).toString(), q.value(2).toString(),
                                       q.value(3).toString()));
            if (!list->count())
                list->addItem("No incidents recorded.");
        }
        catch (const QString &error)
        {
            QMessageBox::warning(parent, "Cannot read incident history", error);
            return changed;
        }
        auto actions = new QHBoxLayout;
        layout->addLayout(actions);
        auto edit = new QPushButton("Edit profile");
        auto move = new QPushButton("Move room");
        move->setObjectName("moveRoom");
        move->setEnabled(data.stayId != 0);
        auto close = new QPushButton("Close");
        close->setObjectName("primary");
        actions->addWidget(edit);
        actions->addWidget(move);
        actions->addStretch();
        actions->addWidget(close);
        QObject::connect(close, &QPushButton::clicked, &dialog, &QDialog::reject);
        QObject::connect(edit, &QPushButton::clicked, &dialog, [&] {
            if (editProfile(&dialog, service, data))
                dialog.accept();
        });
        QObject::connect(move, &QPushButton::clicked, &dialog, [&] {
            try
            {
                if (chooseRoom(&dialog, data))
                    dialog.accept();
            }
            catch (const QString &error)
            {
                QMessageBox::warning(&dialog, "Cannot load rooms", error);
            }
        });
        if (dialog.exec() != QDialog::Accepted)
            return changed;
        changed = true;
    }
}

bool showRoomProfile(QWidget *parent, int id)
{
    RoomProfile data;
    try
    {
        data = loadRoomProfile(id);
    }
    catch (const QString &error)
    {
        QMessageBox::warning(parent, "Cannot load room", error);
        return false;
    }
    QDialog dialog(parent);
    dialog.setWindowTitle("Room profile");
    dialog.resize(640, 540);
    QVBoxLayout layout(&dialog);
    layout.setContentsMargins(24, 22, 24, 22);
    layout.setSpacing(12);
    layout.addWidget(label("Room " + data.number, "heading"));
    auto panel = new QFrame;
    panel->setObjectName("panel");
    auto summary = new QHBoxLayout(panel);
    summary->addWidget(label(data.status, "section"));
    auto counts = label(QString("Occupied beds  %1 / %2      Available beds  %3")
                            .arg(data.occupied)
                            .arg(data.capacity)
                            .arg(data.freeBeds));
    counts->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    summary->addWidget(counts, 1);
    layout.addWidget(panel);
    auto fields = new QFormLayout;
    QLineEdit floor(data.floor);
    floor.setMaxLength(24);
    floor.setPlaceholderText("Optional, e.g. Ground floor");
    QComboBox mode;
    mode.addItems({"In service", "Maintenance", "Out of service"});
    mode.setCurrentText(data.mode);
    mode.setEnabled(!data.occupied);
    fields->addRow("&Floor", &floor);
    fields->addRow("&Service mode", &mode);
    layout.addLayout(fields);
    layout.addWidget(label(data.occupied ? "Move or check out all residents to change the service mode."
                                         : "Only rooms in service can accept new residents."));
    auto list = [&](QString title, const QStringList &items, QString empty) {
        layout.addWidget(label(title, "section"));
        auto rows = new QListWidget;
        rows->setAccessibleName(title);
        rows->setWordWrap(true);
        rows->addItems(items.isEmpty() ? QStringList{empty} : items);
        layout.addWidget(rows, 1);
    };
    if (Access::current().role == Access::Role::Administrator)
    {
        list("Current residents", data.residents, "No current residents");
        list("Completed stays", data.history, "No completed stays");
    }
    else
    {
        floor.setReadOnly(true);
        dialog.resize(520, 260);
    }
    QDialogButtonBox buttons(QDialogButtonBox::Save | QDialogButtonBox::Cancel);
    layout.addWidget(&buttons);
    auto save = buttons.button(QDialogButtonBox::Save);
    save->setObjectName("primary");
    auto changed = [&] { save->setEnabled(floor.text().trimmed() != data.floor || mode.currentText() != data.mode); };
    changed();
    QObject::connect(&floor, &QLineEdit::textChanged, &dialog, changed);
    QObject::connect(&mode, &QComboBox::currentTextChanged, &dialog, changed);
    QObject::connect(&buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    QObject::connect(&buttons, &QDialogButtonBox::accepted, &dialog, [&] {
        try
        {
            saveRoomSettings(data, floor.text(), mode.currentText());
            dialog.accept();
        }
        catch (const EditConflict &)
        {
            QMessageBox::warning(&dialog, "Room changed", "Reopen the room to review the latest settings.");
        }
        catch (const QString &error)
        {
            QMessageBox::warning(&dialog, "Cannot save room", error);
        }
    });
    return dialog.exec() == QDialog::Accepted;
}
