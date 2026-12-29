#pragma once
#include <QStringList>
class QAbstractItemModel;
class QWidget;
class QPagedPaintDevice;

struct PrintTable
{
    QString title, subtitle;
    QStringList columns;
    QList<QStringList> rows;
    static PrintTable snapshot(const QAbstractItemModel &model, QString title, QString subtitle);
    QByteArray csv() const;
    bool render(QPagedPaintDevice &device) const;
    static QString confirmPdfPath(QWidget *parent, QString path);
    bool exportPdf(const QString &path) const;
    void preview(QWidget *parent) const;
};
