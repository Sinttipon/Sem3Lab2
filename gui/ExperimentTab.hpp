#pragma once
#include <QWidget>
#include "Experiment.hpp"
#include "People.hpp"

class BarChart;
class QDoubleSpinBox;
class QLabel;
class QLineEdit;
class QPushButton;
class QSpinBox;
class QTableWidget;

class ExperimentTab : public QWidget
{
    Q_OBJECT

    PeopleDb &db;
    QSpinBox *requestsSpin;
    QDoubleSpinBox *hotShareSpin;
    QDoubleSpinBox *hotProbabilitySpin;
    QSpinBox *seedSpin;
    QSpinBox *delaySpin;
    QLineEdit *sizesEdit;
    QPushButton *saveButton;
    QLabel *statusLabel;
    QTableWidget *table;
    BarChart *hitChart;
    BarChart *timeChart;
    DynamicArray<RunResult> results;

    void RunExperiment();
    void Show();
    void Save();

public:
    ExperimentTab(PeopleDb &database, QWidget *parent = nullptr);
};
