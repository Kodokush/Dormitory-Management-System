#include "dashboard.h"
#include "dashboarddata.h"
#include "rent.h"
#include <QtWidgets>
#include <algorithm>

class MetricButton final : public QPushButton
{
    QLabel *value, *note;
    QString title;

  public:
    MetricButton(QString name, QString label, QString color) : title(label)
    {
        setObjectName(name);
        setProperty("metricCard", true);
        setCursor(Qt::PointingHandCursor);
        setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
        auto grid = new QGridLayout(this);
        grid->setContentsMargins(14, 11, 14, 11);
        grid->setVerticalSpacing(3);
        grid->addWidget(new QLabel(title), 0, 0);
        auto arrow = new QLabel(QString(QChar(0x2197)));
        arrow->setStyleSheet("color:#567287;font-size:17px");
        grid->addWidget(arrow, 0, 1, Qt::AlignRight);
        value = new QLabel;
        value->setObjectName("metric");
        value->setStyleSheet("color:" + color);
        value->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
        note = new QLabel;
        note->setStyleSheet("color:#526a80;font-size:13px");
        note->setWordWrap(true);
        grid->addWidget(value, 1, 0, 1, 2);
        grid->addWidget(note, 2, 0, 1, 2);
        for (auto label : findChildren<QLabel *>())
            label->setAttribute(Qt::WA_TransparentForMouseEvents);
    }
    QSize sizeHint() const override
    {
        return layout()->sizeHint();
    }
    QSize minimumSizeHint() const override
    {
        return layout()->minimumSize();
    }
    void display(QString number, QString caption)
    {
        value->setText(number);
        note->setText(caption);
        setAccessibleName(title + " " + number + " " + caption);
        setToolTip(accessibleName());
    }
};

class ReceiptChart final : public QWidget
{
    std::array<qint64, 6> values{};
    QStringList labels;

  public:
    ReceiptChart()
    {
        setMinimumHeight(116);
        setAccessibleName("Monthly receipts in euros");
    }
    void display(const DashboardData &data)
    {
        values = data.receipts;
        labels.clear();
        QStringList summary;
        for (int i = 0; i < 6; ++i)
        {
            auto date = data.today.addMonths(i - 5);
            labels << QLocale(QLocale::English).toString(date, "MMM");
            summary << date.toString("yyyy-MM") + "    EUR " + rentEuros(values[i]);
        }
        setToolTip(summary.join("\n"));
        setAccessibleDescription(toolTip());
        update();
    }

  protected:
    void paintEvent(QPaintEvent *) override
    {
        if (labels.isEmpty())
            return;
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        auto font = p.font();
        font.setPixelSize(12);
        p.setFont(font);
        const int base = height() - 24;
        const double step = width() / 6.0;
        const auto peak = *std::max_element(values.begin(), values.end());
        for (int i = 0; i < 4; ++i)
        {
            int y = base - i * (base - 20) / 3;
            p.setPen(QColor("#e2eaf1"));
            p.drawLine(0, y, width(), y);
        }
        for (int i = 0; i < 6; ++i)
        {
            int center = qRound((i + 0.5) * step);
            int h = peak ? qRound((base - 20) * double(values[i]) / peak) : 0;
            int w = qMin(42, int(step * 0.6));
            p.setPen(Qt::NoPen);
            p.setBrush(QColor(i == 5 ? "#10665f" : "#75beb7"));
            if (values[i])
                p.drawRoundedRect(QRect(center - w / 2, base - qMax(1, h), w, qMax(1, h)), 4, 4);
            p.setPen(QColor("#173751"));
            auto amount = rentEuros(values[i]);
            if (p.fontMetrics().horizontalAdvance(amount) > step - 3)
                amount = QString::number(values[i] / 100.0, 'g', 3);
            p.drawText(QRect(center - int(step / 2), base - h - 19, int(step), 18), Qt::AlignCenter, amount);
            p.drawText(QRect(center - int(step / 2), base + 3, int(step), 20), Qt::AlignCenter, labels.at(i));
        }
    }
};

Dashboard::Dashboard(std::function<void(Section)> navigate)
{
    auto grid = new QGridLayout(this);
    grid->setContentsMargins(0, 0, 0, 0);
    grid->setSpacing(12);
    auto card = [&](int column, QString name, QString title, Section section, QString color) {
        auto button = new MetricButton(name, title, color);
        connect(button, &QPushButton::clicked, this, [navigate, section] { navigate(section); });
        grid->addWidget(button, 0, column);
        grid->setColumnStretch(column, 1);
        return button;
    };
    payments = card(0, "receiptsCard", "Receipts (EUR)", Payments, "#10665f");
    rent = card(1, "rentCard", "Rent due (EUR)", Rent, "#aa4b18");
    maintenance = card(2, "maintenanceCard", "Maintenance", Rooms, "#285b93");
    incidents = card(3, "incidentsCard", "Unresolved incidents", Incidents, "#8a4c24");
    auto panel = [&](int row, int column, int span) {
        auto frame = new QFrame;
        frame->setObjectName("panel");
        grid->addWidget(frame, row, column, 1, span);
        return frame;
    };
    auto line = new QHBoxLayout(panel(1, 0, 4));
    line->setContentsMargins(16, 12, 16, 12);
    capacity = new QLabel;
    line->addWidget(capacity);
    usage = new QProgressBar;
    usage->setAccessibleName("Occupancy of in-service beds");
    usage->setTextVisible(false);
    line->addWidget(usage, 1);
    percent = new QLabel;
    line->addWidget(percent);
    auto box = [&](int row, int column, QString title) {
        auto layout = new QVBoxLayout(panel(row, column, 2));
        layout->setContentsMargins(15, 10, 15, 9);
        layout->setSpacing(6);
        auto heading = new QLabel(title);
        heading->setObjectName("section");
        layout->addWidget(heading);
        return layout;
    };
    chart = new ReceiptChart;
    box(2, 0, "Receipts by month (EUR)")->addWidget(chart, 1);
    auto list = [&](int row, int col, QString title) {
        auto rows = new QListWidget;
        rows->setObjectName("dashboardRows");
        rows->setAccessibleName(title);
        rows->setSelectionMode(QAbstractItemView::NoSelection);
        rows->setTextElideMode(Qt::ElideNone);
        rows->setWordWrap(true);
        rows->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        rows->setMinimumHeight(75);
        box(row, col, title)->addWidget(rows, 1);
        return rows;
    };
    recent = list(2, 2, "Latest payments");
    vacancies = list(3, 0, "Rooms with availability");
    arrivals = list(3, 2, "Latest check-ins");
    grid->setRowStretch(2, 6);
    grid->setRowStretch(3, 5);
}

void Dashboard::refresh()
{
    auto data = loadDashboard(QDate::currentDate());
    auto month = QLocale(QLocale::English).toString(data.today, "MMMM yyyy");
    payments->display(rentEuros(data.receipts.back()), month);
    auto caption = QString::number(data.debtors) + (data.debtors == 1 ? " resident" : " residents");
    if (data.missingCharges)
        caption += QString(" / %1 to review").arg(data.missingCharges);
    else
        caption += " / " + QLocale(QLocale::English).toString(data.today, "MMM yyyy");
    rent->display(rentEuros(data.outstanding), caption);
    maintenance->display(QString::number(data.maintenance),
                         QString("%1 rooms / %2 out of service").arg(data.rooms).arg(data.outOfService));
    incidents->display(QString::number(data.open + data.inReview),
                       QString("%1 open / %2 in review").arg(data.open).arg(data.inReview));
    int beds = data.occupied + data.freeBeds;
    int occupancy = beds ? qRound(100.0 * data.occupied / beds) : 0;
    capacity->setText(
        QString("Bed occupancy      %1 occupied   /   %2 available     ").arg(data.occupied).arg(data.freeBeds));
    usage->setValue(occupancy);
    percent->setText(QString::number(occupancy) + "%");
    chart->display(data);
    auto fill = [](QListWidget *list, const QStringList &items, QString empty) {
        list->clear();
        list->addItems(items.isEmpty() ? QStringList{empty} : items);
    };
    fill(recent, data.recent, "No payments yet.");
    fill(vacancies, data.vacancies, data.rooms ? "No beds available." : "Add a room to get started.");
    fill(arrivals, data.arrivals, "No check-ins yet.");
}
