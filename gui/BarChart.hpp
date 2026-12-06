#pragma once
// Простая столбчатая диаграмма без дополнительных модулей Qt (рисуется через QPainter).
#include <QPainter>
#include <QPalette>
#include <QString>
#include <QWidget>
#include "DynamicArray.hpp"

class BarChart : public QWidget
{
    QString title;
    QString suffix;
    DynamicArray<QString> labels;
    DynamicArray<double> values;
    double fixedMax = 0.0; // 0 означает «по данным»

public:
    explicit BarChart(QWidget *parent = nullptr) : QWidget(parent)
    {
        setMinimumHeight(230);
        setMinimumWidth(260);
    }

    void Reset(const QString &chartTitle, const QString &valueSuffix, double maxValue = 0.0)
    {
        title = chartTitle;
        suffix = valueSuffix;
        fixedMax = maxValue;
        labels.Clear();
        values.Clear();
        update();
    }

    void AddBar(const QString &label, double value)
    {
        labels.Append(label);
        values.Append(value);
        update();
    }

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        const QColor ink = palette().color(QPalette::WindowText);
        const QColor bar = palette().color(QPalette::Highlight);
        QColor grid = ink;
        grid.setAlpha(50);

        p.setPen(ink);
        QFont titleFont = font();
        titleFont.setBold(true);
        p.setFont(titleFont);
        p.drawText(QRect(0, 4, width(), 20), Qt::AlignHCenter | Qt::AlignVCenter, title);
        p.setFont(font());

        const int left = 52, right = 12, top = 32, bottom = 44;
        const QRect plot(left, top, width() - left - right, height() - top - bottom);
        if (plot.width() <= 10 || plot.height() <= 10)
            return;

        if (values.GetLength() == 0)
        {
            p.drawText(plot, Qt::AlignCenter, QString::fromUtf8("нет данных"));
            return;
        }

        double maxValue = fixedMax;
        if (maxValue <= 0.0)
        {
            for (std::size_t i = 0; i < values.GetLength(); ++i)
                if (values[i] > maxValue)
                    maxValue = values[i];
            if (maxValue <= 0.0)
                maxValue = 1.0;
        }

        for (int step = 0; step <= 4; ++step)
        {
            const double ratio = step / 4.0;
            const int y = plot.bottom() - static_cast<int>(ratio * plot.height());
            p.setPen(grid);
            p.drawLine(plot.left(), y, plot.right(), y);
            p.setPen(ink);
            p.drawText(QRect(0, y - 8, left - 6, 16), Qt::AlignRight | Qt::AlignVCenter,
                       QString::number(maxValue * ratio, 'g', 3));
        }

        const int count = static_cast<int>(values.GetLength());
        const double slot = static_cast<double>(plot.width()) / count;
        const double barWidth = slot * 0.62;
        for (int i = 0; i < count; ++i)
        {
            const double value = values[static_cast<std::size_t>(i)];
            const double h = value / maxValue * plot.height();
            const double x = plot.left() + slot * i + (slot - barWidth) / 2.0;
            p.setPen(Qt::NoPen);
            p.setBrush(bar);
            p.drawRect(QRectF(x, plot.bottom() - h, barWidth, h));

            p.setPen(ink);
            const QRectF valueBox(plot.left() + slot * i, plot.bottom() - h - 18, slot, 16);
            p.drawText(valueBox, Qt::AlignHCenter | Qt::AlignVCenter, QString::number(value, 'g', 3) + suffix);
            const QRectF labelBox(plot.left() + slot * i, plot.bottom() + 4, slot, 32);
            p.drawText(labelBox, Qt::AlignHCenter | Qt::AlignTop | Qt::TextWordWrap, labels[static_cast<std::size_t>(i)]);
        }
        p.setPen(ink);
        p.drawLine(plot.bottomLeft(), plot.bottomRight());
    }
};
