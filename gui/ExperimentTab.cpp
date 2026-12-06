#include "ExperimentTab.hpp"
#include <QComboBox>
#include <QCoreApplication>
#include <QDoubleSpinBox>
#include <QFileDialog>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QProgressDialog>
#include <QPushButton>
#include <QSpinBox>
#include <QVBoxLayout>
#include "BarChart.hpp"
#include "Csv.hpp"
#include "Text.hpp"

namespace
{
// «10, 50 100;500» разбирается в список размеров. Допустимы цифры и разделители (пробел, запятая, точка с запятой).
DynamicArray<std::size_t> ParseSizes(const std::string &text)
{
    DynamicArray<std::size_t> sizes;
    std::size_t value = 0;
    int digits = 0;
    auto flush = [&]() {
        if (digits == 0)
            return;
        if (value == 0)
            throw InvalidArgument("Размер кеша должен быть больше 0");
        sizes.Append(value);
        value = 0;
        digits = 0;
    };
    for (char ch : text)
    {
        if (ch >= '0' && ch <= '9')
        {
            if (++digits > 9)
                throw InvalidArgument("Слишком большой размер кеша в списке");
            value = value * 10 + static_cast<std::size_t>(ch - '0');
        }
        else if (ch == ',' || ch == ' ' || ch == ';')
        {
            flush();
        }
        else
        {
            throw InvalidArgument(std::string("В списке размеров допустимы только числа и разделители, найден символ '") + ch + "'");
        }
    }
    flush();
    if (sizes.GetLength() == 0)
        throw InvalidArgument("Введите хотя бы один размер кеша, например: 10, 50, 100, 500");
    return sizes;
}

// Окно прогресса с отменой. Прогресс обновляется из ядра, поэтому обрабатываем события окна вручную.
class ProgressScope
{
    QProgressDialog dialog;

public:
    ProgressScope(QWidget *parent, const QString &text) : dialog(text, Q("Отмена"), 0, 1000, parent)
    {
        dialog.setWindowModality(Qt::WindowModal);
        dialog.setMinimumDuration(300);
        dialog.setValue(0);
    }

    Progress Callback()
    {
        return [this](std::size_t done, std::size_t total) {
            dialog.setValue(total == 0 ? 0 : static_cast<int>(done * 1000 / total));
            QCoreApplication::processEvents();
            return !dialog.wasCanceled();
        };
    }
};
} // namespace

ExperimentTab::ExperimentTab(SearchService &svc, QWidget *parent) : QWidget(parent), service(svc)
{
    auto *root = new QVBoxLayout(this);

    auto *paramsBox = new QGroupBox(Q("Параметры эксперимента"), this);
    auto *form = new QFormLayout(paramsBox);
    requestsSpin = new QSpinBox(paramsBox);
    requestsSpin->setRange(1, 5000000);
    requestsSpin->setValue(20000);
    distributionCombo = new QComboBox(paramsBox);
    distributionCombo->addItem(Q("«Горячие» записи (часть записей запрашивается чаще)"), static_cast<int>(Distribution::Hot));
    distributionCombo->addItem(Q("Равномерно (все записи равновероятны)"), static_cast<int>(Distribution::Uniform));
    hotShareSpin = new QDoubleSpinBox(paramsBox);
    hotShareSpin->setRange(0.1, 100.0);
    hotShareSpin->setDecimals(1);
    hotShareSpin->setValue(20.0);
    hotShareSpin->setSuffix(Q(" % записей"));
    hotProbabilitySpin = new QDoubleSpinBox(paramsBox);
    hotProbabilitySpin->setRange(0.0, 100.0);
    hotProbabilitySpin->setDecimals(1);
    hotProbabilitySpin->setValue(80.0);
    hotProbabilitySpin->setSuffix(Q(" % запросов"));
    seedSpin = new QSpinBox(paramsBox);
    seedSpin->setRange(0, 2000000000);
    seedSpin->setValue(1);
    delaySpin = new QSpinBox(paramsBox);
    delaySpin->setRange(0, 100000);
    delaySpin->setValue(0);
    delaySpin->setSuffix(Q(" мкс"));
    delaySpin->setToolTip(Q("Искусственная задержка на каждое чтение с диска. 0 = честное чтение файла (оно быстрое: файловый кеш ОС)."));
    cacheSpin = new QSpinBox(paramsBox);
    cacheSpin->setRange(1, 1000000);
    cacheSpin->setValue(100);
    sizesEdit = new QLineEdit(Q("10, 50, 100, 500, 1000"), paramsBox);
    form->addRow(Q("Запросов:"), requestsSpin);
    form->addRow(Q("Поток запросов:"), distributionCombo);
    form->addRow(Q("Горячие записи — их доля:"), hotShareSpin);
    form->addRow(Q("Горячие записи — доля запросов на них:"), hotProbabilitySpin);
    form->addRow(Q("Seed потока:"), seedSpin);
    form->addRow(Q("Задержка чтения диска:"), delaySpin);
    form->addRow(Q("Размер кеша (для сравнения):"), cacheSpin);
    form->addRow(Q("Размеры кеша (для серии):"), sizesEdit);
    root->addWidget(paramsBox);

    auto *buttons = new QHBoxLayout();
    auto *compareButton = new QPushButton(Q("Сравнить режимы: без кеша и с кешем"), this);
    auto *sweepButton = new QPushButton(Q("Серия по размерам кеша"), this);
    saveButton = new QPushButton(Q("Сохранить результат в CSV…"), this);
    saveButton->setEnabled(false);
    buttons->addWidget(compareButton);
    buttons->addWidget(sweepButton);
    buttons->addWidget(saveButton);
    buttons->addStretch(1);
    root->addLayout(buttons);

    statusLabel = new QLabel(Q("Откройте или создайте файл с данными на вкладке «Данные», затем запустите эксперимент."), this);
    statusLabel->setWordWrap(true);
    root->addWidget(statusLabel);

    static const char *titles[] = {"Режим", "Запросов", "Попаданий", "Промахов", "Доля попаданий", "Чтений диска", "Время", "Быстрее, раз"};
    table = MakeTable(this, titles);
    table->setMaximumHeight(190);
    root->addWidget(table);

    auto *charts = new QHBoxLayout();
    hitChart = new BarChart(this);
    timeChart = new BarChart(this);
    hitChart->Reset(Q("Доля попаданий в кеш"), Q(" %"), 100.0);
    timeChart->Reset(Q("Время выполнения"), Q(" с"));
    charts->addWidget(hitChart, 1);
    charts->addWidget(timeChart, 1);
    root->addLayout(charts, 1);

    connect(compareButton, &QPushButton::clicked, this, [this]() { RunCompare(); });
    connect(sweepButton, &QPushButton::clicked, this, [this]() { RunSweepSeries(); });
    connect(saveButton, &QPushButton::clicked, this, [this]() { Save(); });
    connect(distributionCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this](int) {
        const bool hot = distributionCombo->currentData().toInt() == static_cast<int>(Distribution::Hot);
        hotShareSpin->setEnabled(hot);
        hotProbabilitySpin->setEnabled(hot);
    });
}

void ExperimentTab::Refresh() {}

WorkloadSpec ExperimentTab::ReadSpec() const
{
    WorkloadSpec spec;
    spec.requests = static_cast<std::size_t>(requestsSpin->value());
    spec.distribution = static_cast<Distribution>(distributionCombo->currentData().toInt());
    spec.hotShare = hotShareSpin->value() / 100.0;
    spec.hotProbability = hotProbabilitySpin->value() / 100.0;
    spec.seed = static_cast<std::uint64_t>(seedSpin->value());
    return spec;
}

void ExperimentTab::RunCompare()
{
    Guarded(this, [this]() {
        if (!service.IsOpen() || service.GetCount() == 0)
            throw InvalidArgument("В хранилище нет записей: создайте или сгенерируйте данные на вкладке «Данные»");

        DynamicArray<std::size_t> ids = MakeWorkload(service.GetCount(), ReadSpec());
        const std::size_t cacheSize = static_cast<std::size_t>(cacheSpin->value());

        ProgressScope progress(this, Q("Выполняются запросы…"));
        CompareResult result = Compare(service.GetFile(), static_cast<std::size_t>(delaySpin->value()), cacheSize, ids, progress.Callback());
        if (result.withoutCache.cancelled || result.withCache.cancelled)
        {
            statusLabel->setText(Q("Эксперимент отменён."));
            return;
        }

        lastCompare = result;
        lastCacheSize = cacheSize;
        last = Last::Compare;
        saveButton->setEnabled(true);

        DynamicArray<Row> rows;
        Row none;
        none.label = Q("Без кеша");
        none.result = result.withoutCache;
        rows.Append(none);
        Row cached;
        cached.label = Q("LRU-кеш, N = ") + QString::number(cacheSize);
        cached.cacheSize = cacheSize;
        cached.result = result.withCache;
        rows.Append(cached);
        Show(rows);

        QString text = result.SameData() ? Q("Обе реализации вернули одни и те же данные. ") : Q("ВНИМАНИЕ: данные режимов не совпали! ");
        if (result.withCache.seconds > 0.0)
            text += Q("С кешем быстрее в ") + QString::number(result.withoutCache.seconds / result.withCache.seconds, 'f', 2) + Q(" раза по времени, ");
        text += Q("обращений к диску: ") + QString::number(result.withoutCache.diskReads) + Q(" без кеша против ") +
                QString::number(result.withCache.diskReads) + Q(" с кешем.");
        statusLabel->setText(text);
    });
}

void ExperimentTab::RunSweepSeries()
{
    Guarded(this, [this]() {
        if (!service.IsOpen() || service.GetCount() == 0)
            throw InvalidArgument("В хранилище нет записей: создайте или сгенерируйте данные на вкладке «Данные»");

        DynamicArray<std::size_t> sizes = ParseSizes(S(sizesEdit->text()));
        DynamicArray<std::size_t> ids = MakeWorkload(service.GetCount(), ReadSpec());

        ProgressScope progress(this, Q("Серия запросов…"));
        SweepResult result = RunSweep(service.GetFile(), static_cast<std::size_t>(delaySpin->value()), sizes, ids, progress.Callback());
        if (result.cancelled)
        {
            statusLabel->setText(Q("Серия отменена."));
            return;
        }

        lastSweep = result;
        last = Last::Sweep;
        saveButton->setEnabled(true);

        DynamicArray<Row> rows;
        Row none;
        none.label = Q("Без кеша");
        none.result = result.baseline;
        rows.Append(none);
        for (std::size_t i = 0; i < result.points.GetLength(); ++i)
        {
            Row row;
            row.cacheSize = result.points[i].cacheSize;
            row.label = Q("LRU-кеш, N = ") + QString::number(row.cacheSize);
            row.result = result.points[i].result;
            rows.Append(row);
        }
        Show(rows);
        bool sameData = true;
        for (std::size_t i = 0; i < result.points.GetLength(); ++i)
            sameData = sameData && result.points[i].result.checksum == result.baseline.checksum;
        statusLabel->setText(Q("Серия выполнена: ") + QString::number(sizes.GetLength()) + Q(" размеров кеша на одном потоке из ") +
                             QString::number(ids.GetLength()) + Q(" запросов. ") +
                             (sameData ? Q("Данные во всех режимах совпали.") : Q("ВНИМАНИЕ: данные режимов не совпали!")));
    });
}

void ExperimentTab::Show(const DynamicArray<Row> &rows)
{
    table->setRowCount(0);
    hitChart->Reset(Q("Доля попаданий в кеш"), Q(" %"), 100.0);
    timeChart->Reset(Q("Время выполнения"), Q(" с"));

    const double baseSeconds = rows.GetLength() > 0 ? rows[0].result.seconds : 0.0;
    for (std::size_t i = 0; i < rows.GetLength(); ++i)
    {
        const Row &row = rows[i];
        const RunResult &r = row.result;
        const int line = static_cast<int>(i);
        const bool cached = row.cacheSize > 0;
        table->insertRow(line);
        SetCell(table, line, 0, row.label);
        SetCell(table, line, 1, QString::number(r.requests));
        SetCell(table, line, 2, cached ? QString::number(r.hits) : Q("—"));
        SetCell(table, line, 3, cached ? QString::number(r.misses) : Q("—"));
        SetCell(table, line, 4, cached ? Percent(r.HitRate()) : Q("—"));
        SetCell(table, line, 5, QString::number(r.diskReads));
        SetCell(table, line, 6, Seconds(r.seconds));
        SetCell(table, line, 7, (cached && r.seconds > 0.0) ? QString::number(baseSeconds / r.seconds, 'f', 2) : Q("—"));

        if (cached)
            hitChart->AddBar(QString::number(row.cacheSize), r.HitRate() * 100.0);
        timeChart->AddBar(cached ? QString::number(row.cacheSize) : Q("без кеша"), r.seconds);
    }
}

void ExperimentTab::Save()
{
    if (last == Last::None)
        return;
    const QString path = QFileDialog::getSaveFileName(this, Q("Сохранить результат"),
                                                      last == Last::Sweep ? Q("sweep.csv") : Q("compare.csv"), Q("CSV (*.csv)"));
    if (path.isEmpty())
        return;
    Guarded(this, [&]() {
        if (last == Last::Sweep)
            WriteSweepCsv(S(path), lastSweep);
        else
            WriteCompareCsv(S(path), lastCompare, lastCacheSize);
        statusLabel->setText(Q("Сохранено: ") + path);
    });
}
