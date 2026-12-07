#pragma once
#include <QWidget>
#include "Experiment.hpp"
#include "People.hpp"

class QLabel;
class QLineEdit;
class QSpinBox;
class QTableWidget;

class DataTab : public QWidget
{
    Q_OBJECT

    PeopleDb &db;
    CachedPeople &reader;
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

    void AfterOpen(const QString &message);
    void FillPage();

public:
    DataTab(PeopleDb &database, CachedPeople &cachedReader, QWidget *parent = nullptr);
    void Refresh();

signals:
    void dataChanged();
};
