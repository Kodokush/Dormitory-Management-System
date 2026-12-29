#include "forms.h"
#include "services.h"
#include "staydates.h"
#include "storage.h"
#include <QtWidgets>
#include <cmath>

static void populate(QComboBox &box, QString sql, QString empty, QString idLabel = {})
{
    auto q = run(sql);
    while (q.next())
        box.addItem(QString("%1  (%2#%3)").arg(q.value(1).toString(), idLabel, q.value(0).toString()), q.value(0));
    if (!box.count())
        throw empty;
    box.setMinimumWidth(300);
}

void populateResponsibleStaff(QComboBox &box)
{
    box.setObjectName("responsibleStaff");
    box.setAccessibleName("Responsible staff");
    box.addItem("Unassigned", 0);
    auto q = run("SELECT id,name FROM active_staff ORDER BY name,id");
    while (q.next())
        box.addItem(QString("%1 (#%2)").arg(q.value(1).toString(), q.value(0).toString()), q.value(0));
}

bool showForm(QWidget *parent, Operation operation)
{
    QDialog dialog(parent);
    QFormLayout form(&dialog);
    form.setContentsMargins(24, 24, 24, 24);
    form.setSpacing(16);
    QComboBox person, room, staff;
    QString title;
    switch (operation)
    {
    case Operation::CheckIn:
        title = "Check in";
        populate(person,
                 "SELECT id,name FROM active_residents WHERE id NOT IN (SELECT resident FROM stays WHERE departure IS NULL) "
                 "ORDER BY name,id",
                 "Add a resident or check someone out first.");
        populate(room, "SELECT id,number || '  /  ' || free || ' free' FROM active_rooms WHERE free>0 ORDER BY number",
                 "No beds available. Add a room or check someone out first.");
        form.addRow("Resident", &person);
        form.addRow("Room", &room);
        populateResponsibleStaff(staff);
        form.addRow("Responsible staff", &staff);
        break;
    case Operation::CheckOut:
        title = "Check out";
        populate(person,
                 "SELECT stays.id,name || ' (#' || resident || ')  /  Room ' || number || '  /  ' || arrival FROM "
                 "stays JOIN rooms ON rooms.id=room JOIN residents ON "
                 "residents.id=resident WHERE departure IS NULL ORDER BY name",
                 "There are no active stays.", "Stay ");
        form.addRow("Active stay", &person);
        break;
    }
    dialog.setWindowTitle(title);
    QDialogButtonBox buttons(QDialogButtonBox::Cancel);
    auto submit = buttons.addButton(title, QDialogButtonBox::AcceptRole);
    submit->setObjectName("primary");
    submit->setDefault(true);
    person.setPlaceholderText(operation == Operation::CheckOut ? "Select an active stay" : "Select a resident");
    person.setCurrentIndex(-1);
    room.setPlaceholderText("Select a room");
    room.setCurrentIndex(-1);
    auto ready = [&] {
        return person.currentIndex() >= 0 && (operation != Operation::CheckIn || room.currentIndex() >= 0);
    };
    auto updateSubmit = [&] { submit->setEnabled(ready()); };
    QObject::connect(&person, &QComboBox::currentIndexChanged, submit, updateSubmit);
    QObject::connect(&room, &QComboBox::currentIndexChanged, submit, updateSubmit);
    updateSubmit();
    form.addRow(&buttons);
    QObject::connect(&buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    QObject::connect(&buttons, &QDialogButtonBox::accepted, &dialog, [&] {
        if (!ready())
            return;
        int id = person.currentData().toInt();
        try
        {
            switch (operation)
            {
            case Operation::CheckIn:
                checkIn(id, room.currentData().toInt(), staff.currentData().toInt());
                break;
            case Operation::CheckOut:
                checkOut(id);
                break;
            }
            dialog.accept();
        }
        catch (const QString &error)
        {
            QMessageBox::warning(&dialog, "Cannot save", error);
        }
    });
    return dialog.exec() == QDialog::Accepted;
}

void showEditConflict(QDialog &editor)
{
    QMessageBox warning(QMessageBox::Warning, "Record changed",
                        "This record has changed or was removed. Your changes were not saved.", QMessageBox::NoButton,
                        &editor);
    warning.setInformativeText(
        "Keep your draft to copy it, or discard it and reopen the latest record from the table.");
    auto keep = warning.addButton("Keep draft", QMessageBox::RejectRole);
    auto discard = warning.addButton("Discard and refresh", QMessageBox::DestructiveRole);
    warning.setDefaultButton(keep);
    warning.exec();
    if (warning.clickedButton() == discard)
        editor.done(RefreshRequested);
}

int editStaff(QWidget *parent, int id)
{
    QDialog dialog(parent);
    dialog.setWindowTitle(id ? "Edit staff member" : "Add staff member");
    QFormLayout form(&dialog);
    form.setContentsMargins(24, 24, 24, 24);
    form.setSpacing(14);
    QLineEdit name, phone, email;
    name.setObjectName("staffName");
    phone.setPlaceholderText("Optional");
    email.setPlaceholderText("Optional");
    QComboBox position;
    auto roles = run("SELECT id,title FROM positions ORDER BY title");
    while (roles.next())
        position.addItem(roles.value(1).toString(), roles.value(0));
    position.setMinimumWidth(300);
    position.setPlaceholderText("Select a position");
    position.setCurrentIndex(-1);
    std::optional<Original<StaffMember>> original;
    if (id)
    {
        auto row = run("SELECT name,position_id,phone,email FROM staff WHERE id=?", {id});
        if (!row.next())
            throw QString("Staff member no longer exists.");
        original = Original<StaffMember>{
            id, {row.value(0).toString(), row.value(1).toInt(), row.value(2).toString(), row.value(3).toString()}};
        name.setText(row.value(0).toString());
        position.setCurrentIndex(position.findData(row.value(1)));
        phone.setText(row.value(2).toString());
        email.setText(row.value(3).toString());
    }
    form.addRow("Full name", &name);
    form.addRow("Position", &position);
    form.addRow("Phone", &phone);
    form.addRow("Email", &email);
    QDialogButtonBox buttons(QDialogButtonBox::Save | QDialogButtonBox::Cancel);
    form.addRow(&buttons);
    QObject::connect(&buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    QObject::connect(&buttons, &QDialogButtonBox::accepted, &dialog, [&] {
        try
        {
            saveStaff({name.text(), position.currentData().toInt(), phone.text(), email.text()}, original);
            dialog.accept();
        }
        catch (const EditConflict &)
        {
            showEditConflict(dialog);
        }
        catch (const QString &error)
        {
            QMessageBox::warning(&dialog, "Cannot save", error);
        }
    });
    return dialog.exec();
}

QHBoxLayout *numberControls(QAbstractSpinBox &field, bool money)
{
    auto row = new QHBoxLayout;
    field.setButtonSymbols(QAbstractSpinBox::NoButtons);
    field.setAlignment(Qt::AlignCenter);
    field.setMinimumWidth(118);
    field.setAccessibleName(money ? "Amount in euros" : "Number of beds");
    auto step = [&](bool up) {
        auto button = new QPushButton(up ? "+ 1" : QString::fromUtf8("\xe2\x88\x92 1"));
        button->setAutoDefault(false);
        button->setObjectName(up ? "increase" : "decrease");
        QString label = money ? (up ? "Add one euro" : "Subtract one euro") : (up ? "Add one bed" : "Remove one bed");
        button->setAccessibleName(label);
        button->setToolTip(label);
        button->setAutoRepeat(true);
        QObject::connect(button, &QPushButton::clicked, &field,
                         up ? &QAbstractSpinBox::stepUp : &QAbstractSpinBox::stepDown);
        row->addWidget(button);
        return button;
    };
    auto less = step(false);
    row->addWidget(&field, 1);
    auto more = step(true);
    auto bind = [=](auto box) {
        auto sync = [=] {
            less->setEnabled(box->value() > box->minimum());
            more->setEnabled(box->value() < box->maximum());
        };
        QObject::connect(box, &QAbstractSpinBox::editingFinished, less, sync);
        using Box = std::remove_pointer_t<decltype(box)>;
        QObject::connect(box, &Box::valueChanged, less, sync);
        sync();
    };
    if (auto beds = qobject_cast<QSpinBox *>(&field))
        bind(beds);
    else
        bind(qobject_cast<QDoubleSpinBox *>(&field));
    return row;
}

int editIncident(QWidget *parent, int id)
{
    QDialog dialog(parent);
    dialog.setWindowTitle(id ? "Edit incident" : "Report incident");
    QFormLayout form(&dialog);
    form.setContentsMargins(22, 22, 22, 22);
    form.setSpacing(12);
    QComboBox resident, staff, category, status;
    populate(resident, "SELECT id,name FROM active_residents ORDER BY name,id",
             "Add a resident before reporting an incident.");
    populate(staff, "SELECT id,name FROM active_staff ORDER BY name,id", "Add a staff member before reporting an incident.");
    category.addItems({"Noise", "Smoking", "Littering", "Damage", "Other"});
    status.addItems({"Open", "In review", "Resolved"});
    if (!id)
    {
        for (auto box : {&resident, &staff, &category})
        {
            box->setPlaceholderText("Select an option");
            box->setCurrentIndex(-1);
        }
    }
    QDateEdit date(QDate::currentDate());
    date.setDisplayFormat("yyyy-MM-dd");
    date.setMaximumDate(QDate::currentDate());
    date.setButtonSymbols(QAbstractSpinBox::NoButtons);
    QPlainTextEdit details;
    details.setMaximumHeight(100);
    details.setPlaceholderText("Describe what happened");
    std::optional<Original<Incident>> original;
    if (id)
    {
        auto q = run("SELECT resident_id,staff_id,occurred,category,details,status FROM incidents WHERE id=?", {id});
        if (!q.next())
            throw QString("Incident no longer exists.");
        if(resident.findData(q.value(0))<0 || staff.findData(q.value(1))<0)
            throw QString("Restore the archived resident or employee before editing this incident.");
        original = Original<Incident>{id,
                                      {q.value(0).toInt(), q.value(1).toInt(),
                                       QDate::fromString(q.value(2).toString(), Qt::ISODate), q.value(3).toString(),
                                       q.value(4).toString(), q.value(5).toString()}};
        resident.setCurrentIndex(resident.findData(q.value(0)));
        staff.setCurrentIndex(staff.findData(q.value(1)));
        date.setDate(QDate::fromString(q.value(2).toString(), Qt::ISODate));
        category.setCurrentText(q.value(3).toString());
        details.setPlainText(q.value(4).toString());
        status.setCurrentText(q.value(5).toString());
    }
    form.addRow("Resident", &resident);
    form.addRow("Assigned to", &staff);
    form.addRow("Date", &date);
    form.addRow("Category", &category);
    form.addRow("Details", &details);
    form.addRow("Status", &status);
    QDialogButtonBox buttons(QDialogButtonBox::Save | QDialogButtonBox::Cancel);
    form.addRow(&buttons);
    QObject::connect(&buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    QObject::connect(&buttons, &QDialogButtonBox::accepted, &dialog, [&] {
        try
        {
            if (category.currentIndex() < 0)
                throw QString("Choose an incident category.");
            saveIncident({resident.currentData().toInt(), staff.currentData().toInt(), date.date(),
                          category.currentText(), details.toPlainText(), status.currentText()},
                         original);
            dialog.accept();
        }
        catch (const EditConflict &)
        {
            showEditConflict(dialog);
        }
        catch (const QString &error)
        {
            QMessageBox::warning(&dialog, "Cannot save", error);
        }
    });
    return dialog.exec();
}

int editEntry(QWidget *parent, DirectoryService &service, EntryType type, const QModelIndex &index)
{
    const bool resident = type == EntryType::Resident;
    const int id = index.siblingAtColumn(0).data().toInt();
    const QString value = index.siblingAtColumn(1).data().toString();
    const int capacity = index.isValid() && !resident ? index.siblingAtColumn(2).data().toInt() : 1;

    QDialog dialog(parent);
    dialog.setWindowTitle(QString(id ? "Edit " : "Add ") + (resident ? "resident" : "room"));
    QFormLayout form(&dialog);
    QLineEdit input(value);
    input.setMinimumWidth(280);
    form.addRow(resident ? "Full name" : "Room number", &input);
    QSpinBox beds;
    beds.setRange(1, qMax(100, capacity));
    beds.setValue(capacity);
    if (!resident)
        form.addRow("Beds", numberControls(beds, false));
    QDialogButtonBox buttons(QDialogButtonBox::Save | QDialogButtonBox::Cancel);
    form.addRow(&buttons);
    QObject::connect(&buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    QObject::connect(&buttons, &QDialogButtonBox::accepted, &dialog, [&] {
        try
        {
            if (resident)
                service.saveResident(input.text(),
                                     id ? std::make_optional(Original<QString>{id, value}) : std::nullopt);
            else
                service.saveRoom(input.text(), beds.value(),
                                 id ? std::make_optional(Original<Room>{id, {value, capacity}}) : std::nullopt);
            dialog.accept();
        }
        catch (const EditConflict &)
        {
            showEditConflict(dialog);
        }
        catch (const QString &e)
        {
            QMessageBox::warning(&dialog, "Cannot save", e);
            input.setFocus();
        }
    });
    return dialog.exec();
}
bool showStayDates(QWidget *parent, int id)
{
    const auto old = loadStayDates(id);
    QDialog dialog(parent);
    dialog.setWindowTitle("Correct stay dates");
    dialog.setMinimumWidth(530);
    QFormLayout form(&dialog);
    QLabel heading;
    heading.setTextFormat(Qt::PlainText);
    heading.setWordWrap(true);
    heading.setText(QString("Stay #%1    /    %2    /    Room %3").arg(id).arg(old.name, old.number));
    form.addRow(&heading);
    QDateEdit arrival(old.arrival), departure;
    arrival.setObjectName("arrival");
    departure.setObjectName("departure");
    for (auto field : {&arrival, &departure})
    {
        field->setCalendarPopup(true);
        field->setDisplayFormat("yyyy-MM-dd");
        field->setMaximumDate(QDate::currentDate());
    }
    form.addRow("Check-in", &arrival);
    if (old.departure.isValid())
    {
        departure.setDate(old.departure);
        form.addRow("Check-out", &departure);
    }
    else
        form.addRow(new QLabel("Active stay. Use Check out to end this stay."));
    form.addRow(new QLabel("Rent balance in EUR before and after. Negative amounts are due. Positive amounts are credits."));
    QPlainTextEdit summary;
    summary.setReadOnly(true);
    summary.setPlaceholderText("Change a date and preview the monthly balances.");
    form.addRow(&summary);
    QDialogButtonBox buttons(QDialogButtonBox::Cancel);
    auto preview = buttons.addButton("Preview", QDialogButtonBox::ActionRole);
    auto save = buttons.addButton("Save dates", QDialogButtonBox::AcceptRole);
    save->setObjectName("primary");
    preview->setObjectName("previewDates");
    save->setEnabled(false);
    form.addRow(&buttons);
    QStringList reviewed;
    auto end = [&] { return old.departure.isValid() ? departure.date() : QDate(); };
    auto invalidate = [&] {
        reviewed.clear();
        summary.clear();
        save->setEnabled(false);
    };
    for (auto field : {&arrival, &departure})
        QObject::connect(field, &QDateEdit::dateChanged, &dialog, invalidate);
    QObject::connect(preview, &QPushButton::clicked, &dialog, [&] {
        invalidate();
        try
        {
            reviewed = previewDates(old, arrival.date(), end());
            summary.setPlainText(reviewed.join("\n"));
            save->setEnabled(true);
        }
        catch (const QString &error)
        {
            summary.setPlainText(error);
        }
    });
    QObject::connect(&buttons, &QDialogButtonBox::accepted, &dialog, [&] {
        try
        {
            correctDates(old, arrival.date(), end(), reviewed);
            dialog.accept();
        }
        catch (const QString &error)
        {
            invalidate();
            summary.setPlainText(error);
        }
    });
    QObject::connect(&buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    return dialog.exec() == QDialog::Accepted;
}

bool showPayment(QWidget *parent, int id)
{
    QDialog dialog(parent);
    QFormLayout form(&dialog);
    form.setContentsMargins(24, 22, 24, 22);
    form.setSpacing(14);
    dialog.setWindowTitle(id ? "Payment history and correction" : "Record payment");
    QComboBox person, method, purpose, staff;
    QDoubleSpinBox amount;
    QLineEdit period, reason;
    QDateEdit paid;
    PaymentSnapshot original{};
    if (id)
    {
        original = loadPayment(id);
        auto heading = new QLabel;
        heading->setObjectName("section");
        heading->setTextFormat(Qt::PlainText);
        heading->setWordWrap(true);
        heading->setText(QString("Payment #%1    /    %2    /    ").arg(id).arg(original.paid) + original.name +
                         QString(" (#%1)").arg(original.resident));
        form.addRow(heading);
        auto history = new QPlainTextEdit;
        history->setAccessibleName("Payment history, newest first");
        history->setReadOnly(true);
        history->setPlainText(original.history.join("\n\n"));
        history->setMinimumSize(550, 140);
        form.addRow(history);
        form.addRow(new QLabel("Enter the full corrected amount. The original payment stays in the history."));
    }
    else
    {
        populate(person, "SELECT id,name FROM active_residents ORDER BY name,id",
                 "Add a resident before recording a payment.");
        person.setPlaceholderText("Select a resident");
        person.setCurrentIndex(-1);
        form.addRow("&Resident", &person);
    }
    amount.setRange(0, 1000000);
    amount.setDecimals(2);
    amount.setAccessibleName("Amount in euros");
    form.addRow("Amount (EUR)", numberControls(amount, true));
    method.addItems({"Unspecified", "Bank transfer", "Cash", "Card", "Other"});
    purpose.addItems({"Unspecified", "Rent", "Deposit", "Utilities", "Other"});
    method.setObjectName("method");
    purpose.setObjectName("purpose");
    period.setObjectName("period");
    period.setPlaceholderText("Optional, YYYY-MM");
    form.addRow("&Method", &method);
    form.addRow("&Purpose", &purpose);
    form.addRow("&Billing month", &period);
    if (!id)
    {
        populateResponsibleStaff(staff);
        form.addRow("Responsible staff", &staff);
    }
    if (id)
    {
        if (original.details.cents > 100000000)
            throw QString("This payment exceeds the correction form limit.");
        amount.setValue(original.details.cents / 100.0);
        method.setCurrentText(original.details.method);
        purpose.setCurrentText(original.details.purpose);
        period.setText(original.details.period);
        paid.setObjectName("paidDate");
        paid.setDisplayFormat("yyyy-MM-dd");
        paid.setCalendarPopup(true);
        paid.setMaximumDate(QDate::currentDate());
        paid.setDate(QDate::fromString(original.paid, Qt::ISODate));
        form.addRow("Payment date", &paid);
        form.addRow(new QLabel("Payment date affects receipts. Billing month allocates rent."));
        reason.setPlaceholderText("Required for a correction");
        reason.setMaxLength(300);
        reason.setObjectName("reason");
        form.addRow("&Reason", &reason);
    }
    QDialogButtonBox buttons(QDialogButtonBox::Cancel);
    auto submit = buttons.addButton(id ? "Save correction" : "Record payment", QDialogButtonBox::AcceptRole);
    submit->setObjectName("primary");
    submit->setDefault(true);
    form.addRow(&buttons);
    auto update = [&] {
        submit->setEnabled(amount.value() > 0 &&
                           (id ? !reason.text().trimmed().isEmpty() : person.currentIndex() >= 0));
    };
    QObject::connect(&amount, &QDoubleSpinBox::valueChanged, submit, update);
    QObject::connect(&person, &QComboBox::currentIndexChanged, submit, update);
    QObject::connect(&reason, &QLineEdit::textChanged, submit, update);
    update();
    QObject::connect(&buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    QObject::connect(&buttons, &QDialogButtonBox::accepted, &dialog, [&] {
        try
        {
            PaymentDetails details{std::llround(amount.value() * 100), method.currentText(), purpose.currentText(),
                                   period.text().trimmed()};
            if (id)
                correctPayment(original, details, reason.text(), paid.date().toString(Qt::ISODate));
            else
                recordPayment(person.currentData().toInt(), details, staff.currentData().toInt());
            dialog.accept();
        }
        catch (const QString &error)
        {
            QMessageBox::warning(&dialog, "Cannot save payment", error);
        }
    });
    return dialog.exec() == QDialog::Accepted;
}
