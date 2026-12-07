#pragma once
#include <QMainWindow>
#include "Experiment.hpp"
#include "People.hpp"

class CacheTab;
class DataTab;
class ExperimentTab;
class QLabel;
class QTabWidget;
class SearchTab;

class MainWindow : public QMainWindow
{
    Q_OBJECT

    PeopleDb db;
    CachedPeople reader;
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
