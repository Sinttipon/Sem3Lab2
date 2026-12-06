#include "MainWindow.hpp"
#include <QLabel>
#include <QStatusBar>
#include <QTabWidget>
#include "CacheTab.hpp"
#include "DataTab.hpp"
#include "ExperimentTab.hpp"
#include "SearchTab.hpp"
#include "Text.hpp"

MainWindow::MainWindow(QWidget *parent) : QMainWindow(parent)
{
    setWindowTitle(Q("ЛР-2: индексирование и LRU-кеш"));

    tabs = new QTabWidget(this);
    dataTab = new DataTab(service, tabs);
    searchTab = new SearchTab(service, tabs);
    cacheTab = new CacheTab(service, tabs);
    experimentTab = new ExperimentTab(service, tabs);
    tabs->addTab(dataTab, Q("Данные"));
    tabs->addTab(searchTab, Q("Поиск"));
    tabs->addTab(cacheTab, Q("Кеш"));
    tabs->addTab(experimentTab, Q("Эксперимент"));
    setCentralWidget(tabs);

    status = new QLabel(this);
    statusBar()->addWidget(status);
    UpdateStatus();

    // При переходе на вкладку она заново читает состояние сервиса.
    connect(tabs, &QTabWidget::currentChanged, this, [this](int index) {
        switch (index)
        {
        case 1:
            searchTab->Refresh();
            break;
        case 2:
            cacheTab->Refresh();
            break;
        case 3:
            experimentTab->Refresh();
            break;
        default:
            break;
        }
        UpdateStatus();
    });
    connect(dataTab, &DataTab::dataChanged, this, [this]() { UpdateStatus(); });
}

void MainWindow::UpdateStatus()
{
    status->setText(service.IsOpen() ? Q("Записей в хранилище: ") + QString::number(service.GetCount())
                                     : Q("Хранилище не открыто"));
}
