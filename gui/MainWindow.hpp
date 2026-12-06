#pragma once
#include <QMainWindow>
#include "SearchService.hpp"

class CacheTab;
class DataTab;
class ExperimentTab;
class QLabel;
class QTabWidget;
class SearchTab;

// Главное окно: четыре вкладки над одним SearchService. Окно ничего не хранит и не считает:
// вся логика в ядре (include/), здесь только ввод и показ.
class MainWindow : public QMainWindow
{
    Q_OBJECT

    SearchService service;
    QTabWidget *tabs;
    DataTab *dataTab;
    SearchTab *searchTab;
    CacheTab *cacheTab;
    ExperimentTab *experimentTab;
    QLabel *status;

    void UpdateStatus();

public:
    explicit MainWindow(QWidget *parent = nullptr);
};
