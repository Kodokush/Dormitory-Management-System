#include "printing.h"
#include <QtPrintSupport>
#include <QtWidgets>

PrintTable PrintTable::snapshot(const QAbstractItemModel &model, QString title, QString subtitle)
{
    PrintTable result{title, subtitle, {}, {}};
    for (int c = 0; c < model.columnCount(); ++c)
        result.columns << model.headerData(c, Qt::Horizontal).toString();
    for (int r = 0; r < model.rowCount(); ++r)
    {
        QStringList row;
        for (int c = 0; c < model.columnCount(); ++c)
            row << model.index(r, c).data().toString();
        result.rows.append(row);
    }
    return result;
}

QByteArray PrintTable::csv() const
{
    QByteArray data = "\xEF\xBB\xBF";
    auto append = [&](const QStringList &fields) {
        QStringList quoted;
        for (auto value : fields)
        {
            // Keep spreadsheet readers from evaluating user-entered formulas.
            const auto trimmed = value.trimmed();
            if ((!trimmed.isEmpty() && QStringLiteral("=+-@").contains(trimmed.front()))
                || value.startsWith('\t') || value.startsWith('\r') || value.startsWith('\n'))
                value.prepend('\'');
            value.replace("\"", "\"\"");
            quoted << "\"" + value + "\"";
        }
        data += quoted.join(',').toUtf8() + "\r\n";
    };
    append(columns);
    for (const auto &row : rows)
        append(row);
    return data;
}

static QStringList wrap(QString text, const QFont &font, int width)
{
    QStringList parts;
    QTextOption option;
    option.setWrapMode(QTextOption::WrapAtWordBoundaryOrAnywhere);
    for (const auto &paragraph : text.split('\n'))
    {
        QTextLayout layout(paragraph, font);
        layout.setTextOption(option);
        layout.beginLayout();
        while (true)
        {
            auto line = layout.createLine();
            if (!line.isValid())
                break;
            line.setLineWidth(width);
            parts << paragraph.mid(line.textStart(), line.textLength());
        }
        layout.endLayout();
    }
    return parts;
}

static void configure(QPagedPaintDevice &device, bool wide)
{
    device.setPageSize(QPageSize(QPageSize::A4));
    device.setPageOrientation(wide ? QPageLayout::Landscape : QPageLayout::Portrait);
    device.setPageMargins(QMarginsF(14, 14, 14, 14), QPageLayout::Millimeter);
}

bool PrintTable::render(QPagedPaintDevice &device) const
{
    if (columns.isEmpty())
        return false;
    QPainter p;
    if (!p.begin(&device))
        return false;
    // Work in logical units independent of the output resolution.
    qreal scale = device.logicalDpiX() / 120.0;
    p.scale(scale, scale);
    int w = device.width() / scale, h = device.height() / scale;
    QFont body("Arial");
    body.setPixelSize(16);
    QFont bold = body;
    bold.setBold(true);
    QFont heading = bold;
    heading.setPixelSize(30);
    QList<int> edges{0};
    int sum = 0;
    for (auto label : columns)
    {
        sum += label == "ID" ? 5 : label == "Details" ? 35 : label == "Email" ? 24 : label == "Date" ? 13 : 16;
        edges << sum;
    }
    for (int &x : edges)
        x = x * w / sum;
    int page = 0, y = 0;
    auto startPage = [&] {
        if (page && !device.newPage())
            return false;
        ++page;
        p.setPen(QColor("#10665f"));
        p.setFont(bold);
        p.drawText(0, 20, "DORMITORY MANAGER");
        p.setPen(QColor("#172f49"));
        p.setFont(heading);
        p.drawText(0, 62, title);
        p.setFont(body);
        p.drawText(0, 94, subtitle);
        p.drawText(QRect(0, h - 30, w, 28), Qt::AlignRight | Qt::AlignVCenter, QString("Page %1").arg(page));
        p.drawText(0, h - 10, QString("Generated %1").arg(QDate::currentDate().toString(Qt::ISODate)));
        p.fillRect(0, h - 40, w, 1, QColor("#becddd"));
        p.fillRect(0, 116, w, 42, QColor("#173751"));
        p.setPen(Qt::white);
        p.setFont(bold);
        for (int c = 0; c < columns.size(); ++c)
            p.drawText(edges[c] + 6, 143, columns.at(c));
        p.setPen(QColor("#172f49"));
        p.setFont(body);
        y = 158;
        return true;
    };
    if (!startPage() || h < 260)
        return false;
    constexpr int lineHeight = 23;
    for (int r = 0; r < rows.size(); ++r)
    {
        QList<QStringList> cells;
        int lines = 1;
        for (int c = 0; c < columns.size(); ++c)
        {
            cells.append(wrap(rows.at(r).value(c), body, edges[c + 1] - edges[c] - 14));
            lines = qMax(lines, int(cells.last().size()));
        }
        int offset = 0;
        while (offset < lines)
        {
            int available = (h - 55 - y - 16) / lineHeight;
            if (available < 1 || (offset == 0 && lines > available && lines <= (h - 55 - 158 - 16) / lineHeight))
            {
                if (!startPage())
                    return false;
                continue;
            }
            int count = qMin(available, lines - offset);
            int height = count * lineHeight + 16;
            if (r % 2 == 0)
                p.fillRect(0, y, w, height, QColor("#eff5f8"));
            for (int c = 0; c < cells.size(); ++c)
            {
                auto &cell = cells.at(c);
                for (int i = 0; i < count && i + offset < cell.size(); ++i)
                    p.drawText(edges[c] + 6, y + 25 + i * lineHeight, cell.at(offset + i));
            }
            offset += count;
            y += height;
        }
    }
    return p.end();
}

bool PrintTable::exportPdf(const QString &path) const
{
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly))
        return false;
    {
        QPdfWriter writer(&file);
        writer.setResolution(120);
        writer.setTitle(title);
        writer.setCreator("Dormitory Manager");
        configure(writer, columns.size() > 4);
        if (!render(writer))
            return false;
    }
    return file.commit();
}

QString PrintTable::confirmPdfPath(QWidget *parent, QString path)
{
    if (path.isEmpty())
        return {};
    if (!path.endsWith(".pdf", Qt::CaseInsensitive))
        path += ".pdf";
    const QFileInfo target(path);
    if (target.exists() || target.isSymLink())
    {
        QMessageBox confirm(QMessageBox::Question, "Replace PDF?", "Replace the existing file?",
                            QMessageBox::Yes | QMessageBox::Cancel, parent);
        confirm.setTextFormat(Qt::PlainText);
        confirm.setInformativeText(QDir::toNativeSeparators(target.absoluteFilePath()));
        confirm.setDefaultButton(QMessageBox::Cancel);
        if (confirm.exec() != QMessageBox::Yes)
            return {};
    }
    return path;
}

void PrintTable::preview(QWidget *parent) const
{
    QDialog dialog(parent);
    dialog.setWindowTitle(title + " - Print preview");
    dialog.resize(960, 760);
    QPrinter printer(QPrinter::HighResolution);
    configure(printer, columns.size() > 4);
    auto layout = new QVBoxLayout(&dialog);
    auto bar = new QHBoxLayout;
    layout->addLayout(bar);
    auto view = new QPrintPreviewWidget(&printer);
    layout->addWidget(view);
    auto action = [&](QString text, auto callback) {
        auto b = new QPushButton(text);
        b->setAutoDefault(false);
        bar->addWidget(b);
        QObject::connect(b, &QPushButton::clicked, &dialog, callback);
    };
    action("Zoom out", [&] { view->zoomOut(); });
    action("Zoom in", [&] { view->zoomIn(); });
    action("Fit page", [&] { view->fitInView(); });
    bar->addStretch();
    action("Export CSV", [&] {
        QFileDialog picker(&dialog, "Export CSV", QString(), "CSV files (*.csv)");
        picker.setAcceptMode(QFileDialog::AcceptSave);
        picker.setDefaultSuffix("csv");
        picker.selectFile("records.csv");
        if (!picker.exec())
            return;
        const auto path = picker.selectedFiles().first();
        if (!path.endsWith(".csv", Qt::CaseInsensitive))
        {
            QMessageBox::warning(&dialog, "Export failed", "Choose a filename ending in .csv.");
            return;
        }
        QSaveFile file(path);
        const auto data = csv();
        if (!file.open(QIODevice::WriteOnly) || file.write(data) != data.size() || !file.commit())
            QMessageBox::warning(&dialog, "Export failed", file.errorString());
    });
    action("Export PDF", [&] {
        auto selected = QFileDialog::getSaveFileName(&dialog, "Export PDF", title + ".pdf", "PDF files (*.pdf)",
                                                     nullptr, QFileDialog::DontConfirmOverwrite);
        auto path = confirmPdfPath(&dialog, selected);
        if (path.isEmpty())
            return;
        if (!exportPdf(path))
            QMessageBox::warning(&dialog, "Export failed", "Could not write the PDF file.");
    });
    action("Print", [&] {
        QPrintDialog print(&printer, &dialog);
        print.setOption(QAbstractPrintDialog::PrintPageRange, false);
        if (print.exec() == QDialog::Accepted && !render(printer))
            QMessageBox::warning(&dialog, "Print failed", "Could not send the report to the printer.");
    });
    action("Close", [&] { dialog.reject(); });
    QObject::connect(view, &QPrintPreviewWidget::paintRequested, &dialog, [&](QPrinter *target) { render(*target); });
    dialog.exec();
}
