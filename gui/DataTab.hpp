#pragma once
#include <QSpinBox>
#include <QWidget>
#include "SearchService.hpp"

class QLabel;
class QLineEdit;
class QTableWidget;

// Вкладка «Данные»: создание и открытие файла, генерация, ручное добавление, просмотр записей.
class DataTab : public QWidget
{
    Q_OBJECT

    SearchService &service;
    QLineEdit *pathEdit;
    QSpinBox *countSpin;
    QSpinBox *seedSpin;
    QLabel *infoLabel;
    QLineEdit *firstEdit;
    QLineEdit *middleEdit;
    QLineEdit *lastEdit;
    QSpinBox *yearSpin;
    QTableWidget *table;
    QSpinBox *pageSpin;
    QLabel *pageLabel;

    static constexpr int kPageSize = 25;

    void FillPage();

public:
    explicit DataTab(SearchService &svc, QWidget *parent = nullptr);
    void Refresh();

signals:
    void dataChanged();
};
