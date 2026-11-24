#pragma once
#include <QWidget>
#include "SearchService.hpp"

class QCheckBox;
class QLabel;
class QSpinBox;
class QTableWidget;

// Вкладка «Кеш»: настройка LRU-кеша, пошаговое чтение записей, содержимое кеша и статистика.
class CacheTab : public QWidget
{
    Q_OBJECT

    SearchService &service;
    QCheckBox *enabledBox;
    QSpinBox *sizeSpin;
    QSpinBox *idSpin;
    QLabel *stepLabel;
    QLabel *statsLabel;
    QTableWidget *table;
    std::size_t diskBase = 0; // значение счётчика чтений диска в момент последнего сброса

    void RefreshView();

public:
    explicit CacheTab(SearchService &svc, QWidget *parent = nullptr);
    void Refresh();
};
