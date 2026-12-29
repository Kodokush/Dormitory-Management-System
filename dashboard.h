#pragma once
#include "tablepage.h"
#include <QWidget>
#include <functional>
class QLabel;
class QProgressBar;
class QListWidget;
class ReceiptChart;
class MetricButton;

class Dashboard final : public QWidget
{
  public:
    explicit Dashboard(std::function<void(Section)> navigate);
    void refresh();

  private:
    MetricButton *payments, *rent, *maintenance, *incidents;
    QLabel *capacity, *percent;
    QProgressBar *usage;
    ReceiptChart *chart;
    QListWidget *recent, *vacancies, *arrivals;
};
