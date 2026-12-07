#pragma once
#include <QWidget>
#include "Experiment.hpp"
#include "People.hpp"

class QLabel;
class QLineEdit;
class QTableWidget;

class SearchTab : public QWidget
{
    Q_OBJECT

    PeopleDb &db;
    CachedPeople &reader;
    QLineEdit *valueEdit;
    QLabel *resultLabel;
    QLabel *indexLabel;
    QTableWidget *table;

    void RunSearch();
    void ShowIndex();

public:
    SearchTab(PeopleDb &database, CachedPeople &cachedReader, QWidget *parent = nullptr);
    void Refresh();
};
