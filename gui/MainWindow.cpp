#include "MainWindow.hpp"
#include <QLabel>
#include <QStatusBar>
#include <QTabWidget>
#include "CacheTab.hpp"
#include "DataTab.hpp"
#include "ExperimentTab.hpp"
#include "SearchTab.hpp"
#include "Text.hpp"

MainWindow::MainWindow(QWidget *parent) : QMainWindow(parent), reader(db, 100)
{
    setWindowTitle(Q("ЛР-2: LRU-кеш"));

    tabs = new QTabWidget(this);
    dataTab = new DataTab(db, reader, tabs);
    searchTab = new SearchTab(db, reader, tabs);
    cacheTab = new CacheTab(db, reader, tabs);
    experimentTab = new ExperimentTab(db, tabs);
    tabs->addTab(dataTab, Q("Данные"));
    tabs->addTab(searchTab, Q("Поиск"));
    tabs->addTab(cacheTab, Q("Кеш"));
    tabs->addTab(experimentTab, Q("Эксперимент"));
    setCentralWidget(tabs);

    status = new QLabel(this);
    statusBar()->addWidget(status);
    UpdateStatus();

    connect(tabs, &QTabWidget::currentChanged, this, [this](int index) {
        if (index == 1)
            searchTab->Refresh();
        else if (index == 2)
            cacheTab->Refresh();
        UpdateStatus();
    });
    connect(dataTab, &DataTab::dataChanged, this, [this]() { UpdateStatus(); });
}

void MainWindow::UpdateStatus()
{
    status->setText(db.IsOpen() ? Q("Записей в файле: ") + QString::number(db.GetCount()) : Q("Файл не открыт"));
}
