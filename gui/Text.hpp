#pragma once
// Мелкие помощники для окон: перевод строк между std::string (UTF-8) и QString,
// форматирование чисел, перехват исключений ядра.
//
// Коллекции Qt (QList, QVector, QStringList, QMap) для хранения данных не используются
// по той же причине, что и стандартные: в курсе нужны собственные структуры.
// QTableWidget и другие виджеты остаются только отображением: данные живут в ядре.
#include <QApplication>
#include <QByteArray>
#include <QHeaderView>
#include <QMessageBox>
#include <QString>
#include <QTableWidget>
#include <QWidget>
#include <cstddef>
#include <exception>
#include <string>

inline QString Q(const std::string &text)
{
    return QString::fromUtf8(text.data(), static_cast<int>(text.size()));
}

inline std::string S(const QString &text)
{
    QByteArray bytes = text.toUtf8();
    return std::string(bytes.constData(), static_cast<std::size_t>(bytes.size()));
}

inline QString Seconds(double value)
{
    return QString::number(value, 'f', 4) + Q(" с");
}

inline QString Percent(double ratio)
{
    return QString::number(ratio * 100.0, 'f', 1) + Q(" %");
}

// Исключение не должно выходить из слота Qt: превращаем его в окно с сообщением.
template <typename Action>
bool Guarded(QWidget *parent, Action action)
{
    try
    {
        action();
        return true;
    }
    catch (const std::exception &error)
    {
        QMessageBox::warning(parent, Q("Ошибка"), Q(error.what()));
        return false;
    }
}

// Курсор ожидания на время долгой операции.
class WaitCursor
{
public:
    WaitCursor() { QApplication::setOverrideCursor(Qt::WaitCursor); }
    ~WaitCursor() { QApplication::restoreOverrideCursor(); }
    WaitCursor(const WaitCursor &) = delete;
    WaitCursor &operator=(const WaitCursor &) = delete;
};

// Таблица только для просмотра; заголовки столбцов — C-массив строк UTF-8.
template <std::size_t N>
QTableWidget *MakeTable(QWidget *parent, const char *(&titles)[N])
{
    QTableWidget *table = new QTableWidget(parent);
    table->setColumnCount(static_cast<int>(N));
    for (std::size_t i = 0; i < N; ++i)
        table->setHorizontalHeaderItem(static_cast<int>(i), new QTableWidgetItem(Q(titles[i])));
    table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    table->setSelectionBehavior(QAbstractItemView::SelectRows);
    table->horizontalHeader()->setStretchLastSection(true);
    return table;
}

inline void SetCell(QTableWidget *table, int row, int column, const QString &text)
{
    table->setItem(row, column, new QTableWidgetItem(text));
}
