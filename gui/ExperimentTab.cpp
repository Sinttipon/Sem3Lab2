#include "ExperimentTab.hpp"
#include <QDoubleSpinBox>
#include <QFileDialog>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QSpinBox>
#include <QVBoxLayout>
#include <sstream>
#include "BarChart.hpp"
#include "Text.hpp"

static DynamicArray<std::size_t> ParseSizes(std::string text)
{
    for (char &ch : text)
        if (ch == ',' || ch == ';')
            ch = ' ';
    std::istringstream in(text);
    DynamicArray<std::size_t> sizes;
    long long value = 0;
    while (in >> value)
    {
        if (value <= 0)
            throw InvalidArgument("размер кеша должен быть больше 0");
        sizes.Append(static_cast<std::size_t>(value));
    }
    if (!in.eof() || sizes.GetLength() == 0)
        throw InvalidArgument("введите размеры кеша через запятую, например: 10, 100, 1000");
    return sizes;
}

ExperimentTab::ExperimentTab(PeopleDb &database, QWidget *parent) : QWidget(parent), db(database)
{
    auto *root = new QVBoxLayout(this);

    auto *paramsBox = new QGroupBox(Q("Параметры"), this);
    auto *form = new QFormLayout(paramsBox);
    requestsSpin = new QSpinBox(paramsBox);
    requestsSpin->setRange(1, 5000000);
    requestsSpin->setValue(20000);
    hotShareSpin = new QDoubleSpinBox(paramsBox);
    hotShareSpin->setRange(0.1, 100.0);
    hotShareSpin->setValue(20.0);
    hotShareSpin->setSuffix(Q(" % записей"));
    hotProbabilitySpin = new QDoubleSpinBox(paramsBox);
    hotProbabilitySpin->setRange(0.0, 100.0);
    hotProbabilitySpin->setValue(80.0);
    hotProbabilitySpin->setSuffix(Q(" % запросов"));
    seedSpin = new QSpinBox(paramsBox);
    seedSpin->setRange(0, 2000000000);
    seedSpin->setValue(1);
    delaySpin = new QSpinBox(paramsBox);
    delaySpin->setRange(0, 100000);
    delaySpin->setValue(20);
    delaySpin->setSuffix(Q(" мкс"));
    sizesEdit = new QLineEdit(Q("10, 50, 100, 500, 1000"), paramsBox);
    form->addRow(Q("Запросов:"), requestsSpin);
    form->addRow(Q("Горячие записи:"), hotShareSpin);
    form->addRow(Q("Запросы к горячим:"), hotProbabilitySpin);
    form->addRow(Q("Seed:"), seedSpin);
    form->addRow(Q("Задержка диска:"), delaySpin);
    form->addRow(Q("Размеры кеша:"), sizesEdit);
    root->addWidget(paramsBox);

    auto *buttons = new QHBoxLayout();
    auto *runButton = new QPushButton(Q("Запустить"), this);
    saveButton = new QPushButton(Q("Сохранить в CSV…"), this);
    saveButton->setEnabled(false);
    buttons->addWidget(runButton);
    buttons->addWidget(saveButton);
    buttons->addStretch(1);
    root->addLayout(buttons);

    statusLabel = new QLabel(this);
    statusLabel->setWordWrap(true);
    root->addWidget(statusLabel);

    static const char *titles[] = {"Режим", "Запросов", "Попаданий", "Промахов", "Доля попаданий", "Чтений диска", "Время"};
    table = MakeTable(this, titles);
    table->setMaximumHeight(190);
    root->addWidget(table);

    auto *charts = new QHBoxLayout();
    hitChart = new BarChart(this);
    timeChart = new BarChart(this);
    charts->addWidget(hitChart, 1);
    charts->addWidget(timeChart, 1);
    root->addLayout(charts, 1);

    connect(runButton, &QPushButton::clicked, this, [this]() { RunExperiment(); });
    connect(saveButton, &QPushButton::clicked, this, [this]() { Save(); });
}

void ExperimentTab::RunExperiment()
{
    WaitCursor wait;
    Guarded(this, [this]() {
        DynamicArray<std::size_t> sizes = ParseSizes(S(sizesEdit->text()));
        DynamicArray<std::size_t> ids =
            MakeRequests(static_cast<std::size_t>(requestsSpin->value()), db.GetCount(), hotShareSpin->value() / 100.0,
                         hotProbabilitySpin->value() / 100.0, static_cast<std::uint64_t>(seedSpin->value()));
        results = RunSeries(db, ids, sizes, static_cast<std::size_t>(delaySpin->value()));
        saveButton->setEnabled(true);
        Show();
    });
}

void ExperimentTab::Show()
{
    table->setRowCount(0);
    hitChart->Reset(Q("Доля попаданий"), Q(" %"), 100.0);
    timeChart->Reset(Q("Время"), Q(" с"));

    for (std::size_t i = 0; i < results.GetLength(); ++i)
    {
        const RunResult &r = results[i];
        const bool cached = r.cacheSize > 0;
        const QString label = cached ? Q("кеш ") + QString::number(r.cacheSize) : Q("без кеша");
        const int line = static_cast<int>(i);
        table->insertRow(line);
        SetCell(table, line, 0, label);
        SetCell(table, line, 1, QString::number(r.requests));
        SetCell(table, line, 2, QString::number(r.hits));
        SetCell(table, line, 3, QString::number(r.misses));
        SetCell(table, line, 4, Percent(r.HitRate()));
        SetCell(table, line, 5, QString::number(r.diskReads));
        SetCell(table, line, 6, Seconds(r.seconds));
        if (cached)
            hitChart->AddBar(QString::number(r.cacheSize), r.HitRate() * 100.0);
        timeChart->AddBar(label, r.seconds);
    }

    const RunResult &best = results[results.GetLength() - 1];
    if (best.seconds > 0.0)
        statusLabel->setText(Q("Самый большой кеш быстрее чтения без кеша в ") +
                             QString::number(results[0].seconds / best.seconds, 'f', 2) + Q(" раза."));
}

void ExperimentTab::Save()
{
    const QString path = QFileDialog::getSaveFileName(this, Q("Сохранить"), Q("results.csv"), Q("CSV (*.csv)"));
    if (path.isEmpty())
        return;
    if (Guarded(this, [&]() { SaveCsv(S(path), results); }))
        statusLabel->setText(Q("Сохранено: ") + path);
}
