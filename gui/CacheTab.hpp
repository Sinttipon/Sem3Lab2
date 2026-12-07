#pragma once
#include <QWidget>
#include "Experiment.hpp"
#include "People.hpp"

class QLabel;
class QSpinBox;
class QTableWidget;

class CacheTab : public QWidget
{
    Q_OBJECT

    PeopleDb &db;
    CachedPeople &reader;
    QSpinBox *sizeSpin;
    QSpinBox *idSpin;
    QLabel *stepLabel;
    QLabel *statsLabel;
    QTableWidget *table;

public:
    CacheTab(PeopleDb &database, CachedPeople &cachedReader, QWidget *parent = nullptr);
    void Refresh();
};
