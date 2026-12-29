#include "archiveui.h"
#include <QSqlError>
#include <QSqlQueryModel>
#include <QtWidgets>

bool confirmArchive(QWidget *parent, Archive::Kind kind, int id, const QString &label)
{
    QMessageBox box(QMessageBox::Question, "Archive record", QString("Archive %1 (#%2)?").arg(label).arg(id),
                    QMessageBox::Cancel, parent);
    box.setTextFormat(Qt::PlainText);
    QString info = "This record will leave active lists. History stays available. You can restore it using View archive.";
    if (kind == Archive::Kind::Staff)
        info += " Sign-in accounts remain unchanged.";
    box.setInformativeText(info);
    auto confirm = box.addButton("Archive", QMessageBox::AcceptRole);
    box.setDefaultButton(QMessageBox::Cancel);
    box.exec();
    if (box.clickedButton() != confirm)
        return false;
    Archive::change(kind, id, label, false);
    return true;
}

bool showArchive(QWidget *parent, Archive::Kind kind, const QString &title)
{
    QDialog dialog(parent);
    dialog.setWindowTitle("Archived records");
    dialog.resize(640, 430);
    QVBoxLayout layout(&dialog);
    layout.setContentsMargins(22, 22, 22, 22);
    layout.setSpacing(12);
    auto heading = new QLabel("Archived " + title.toLower());
    heading->setObjectName("heading");
    layout.addWidget(heading);
    QLineEdit search;
    search.setPlaceholderText("Search by ID, record or date");
    search.setClearButtonEnabled(true);
    layout.addWidget(&search);
    QSqlQueryModel model;
    model.setQuery(Archive::entries(kind));
    while (model.canFetchMore())
        model.fetchMore();
    if (model.lastError().isValid())
        throw model.lastError().text();
    QSortFilterProxyModel proxy;
    proxy.setSourceModel(&model);
    proxy.setFilterKeyColumn(-1);
    proxy.setFilterCaseSensitivity(Qt::CaseInsensitive);
    QTableView table;
    table.setModel(&proxy);
    table.setSelectionBehavior(QAbstractItemView::SelectRows);
    table.setSelectionMode(QAbstractItemView::SingleSelection);
    table.setEditTriggers(QAbstractItemView::NoEditTriggers);
    table.setAlternatingRowColors(true);
    table.verticalHeader()->hide();
    table.verticalHeader()->setDefaultSectionSize(44);
    table.horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    table.horizontalHeader()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
    layout.addWidget(&table);
    QLabel hint;
    layout.addWidget(&hint);
    QDialogButtonBox buttons(QDialogButtonBox::Close);
    auto restore = buttons.addButton("Restore selected", QDialogButtonBox::AcceptRole);
    restore->setObjectName("primary");
    layout.addWidget(&buttons);
    auto update = [&] {
        restore->setEnabled(table.selectionModel()->hasSelection());
        hint.setText(!model.rowCount()   ? "No archived records."
                     : !proxy.rowCount() ? "No matching records."
                                         : "Restoring returns the selected record to the active list.");
    };
    QObject::connect(&search, &QLineEdit::textChanged, &dialog, [&](const QString &text) {
        proxy.setFilterFixedString(text);
        update();
    });
    QObject::connect(table.selectionModel(), &QItemSelectionModel::selectionChanged, &dialog, update);
    QObject::connect(&buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    QObject::connect(&buttons, &QDialogButtonBox::accepted, &dialog, [&] {
        auto rows = table.selectionModel()->selectedRows();
        if (rows.size() != 1)
            return;
        try
        {
            Archive::change(kind, rows.first().data().toInt(), rows.first().siblingAtColumn(1).data().toString(), true);
            dialog.accept();
        }
        catch (const QString &error)
        {
            QMessageBox::warning(&dialog, "Cannot restore record", error);
        }
    });
    update();
    return dialog.exec() == QDialog::Accepted;
}
