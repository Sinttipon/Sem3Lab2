#pragma once
#include <QWidget>
#include "Benchmark.hpp"
#include "SearchService.hpp"
#include "Workload.hpp"

class BarChart;
class QComboBox;
class QDoubleSpinBox;
class QLabel;
class QLineEdit;
class QPushButton;
class QSpinBox;
class QTableWidget;

// Вкладка «Эксперимент»: измерение времени и сравнение режимов «без кеша» и «с кешем»
// на одном и том же потоке запросов; серия по размеру кеша; выгрузка в CSV.
class ExperimentTab : public QWidget
{
    Q_OBJECT

    enum class Last
    {
        None,
        Compare,
        Sweep
    };

    // Строка итоговой таблицы и графиков.
    struct Row
    {
        QString label;
        std::size_t cacheSize = 0;
        RunResult result;
    };

    SearchService &service;
    QSpinBox *requestsSpin;
    QComboBox *distributionCombo;
    QDoubleSpinBox *hotShareSpin;
    QDoubleSpinBox *hotProbabilitySpin;
    QSpinBox *seedSpin;
    QSpinBox *delaySpin;
    QSpinBox *cacheSpin;
    QLineEdit *sizesEdit;
    QLabel *statusLabel;
    QTableWidget *table;
    BarChart *hitChart;
    BarChart *timeChart;
    QPushButton *saveButton;

    Last last = Last::None;
    CompareResult lastCompare;
    std::size_t lastCacheSize = 0;
    SweepResult lastSweep;

    WorkloadSpec ReadSpec() const;
    void RunCompare();
    void RunSweepSeries();
    void Show(const DynamicArray<Row> &rows);
    void Save();

public:
    explicit ExperimentTab(SearchService &svc, QWidget *parent = nullptr);
    void Refresh();
};
