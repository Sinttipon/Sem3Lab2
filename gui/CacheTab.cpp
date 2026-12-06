#include "CacheTab.hpp"
#include <QCheckBox>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QSpinBox>
#include <QVBoxLayout>
#include "Text.hpp"

CacheTab::CacheTab(SearchService &svc, QWidget *parent) : QWidget(parent), service(svc)
{
    auto *root = new QVBoxLayout(this);

    auto *settingsBox = new QGroupBox(Q("Настройка кеша"), this);
    auto *settings = new QHBoxLayout(settingsBox);
    enabledBox = new QCheckBox(Q("Кеш включён"), settingsBox);
    enabledBox->setChecked(service.IsCacheEnabled());
    sizeSpin = new QSpinBox(settingsBox);
    sizeSpin->setRange(1, 1000000);
    sizeSpin->setValue(static_cast<int>(service.CacheSize()));
    auto *applyButton = new QPushButton(Q("Применить (кеш очистится)"), settingsBox);
    auto *resetButton = new QPushButton(Q("Сбросить статистику и кеш"), settingsBox);
    settings->addWidget(enabledBox);
    settings->addWidget(new QLabel(Q("Размер N:"), settingsBox));
    settings->addWidget(sizeSpin);
    settings->addWidget(applyButton);
    settings->addWidget(resetButton);
    settings->addStretch(1);
    root->addWidget(settingsBox);

    auto *stepBox = new QGroupBox(Q("Пошаговое чтение записи по номеру"), this);
    auto *step = new QHBoxLayout(stepBox);
    idSpin = new QSpinBox(stepBox);
    idSpin->setRange(0, 0);
    auto *readButton = new QPushButton(Q("Прочитать"), stepBox);
    stepLabel = new QLabel(Q("Выберите номер записи и нажмите «Прочитать»."), stepBox);
    step->addWidget(new QLabel(Q("Номер записи:"), stepBox));
    step->addWidget(idSpin);
    step->addWidget(readButton);
    step->addWidget(stepLabel, 1);
    root->addWidget(stepBox);

    statsLabel = new QLabel(this);
    root->addWidget(statsLabel);

    root->addWidget(new QLabel(Q("Содержимое кеша: сверху самая свежая запись, снизу самая давняя (её вытеснят первой)."), this));
    static const char *titles[] = {"Позиция", "№ записи", "ФИО", "Год рождения"};
    table = MakeTable(this, titles);
    root->addWidget(table, 1);

    connect(applyButton, &QPushButton::clicked, this, [this]() {
        if (Guarded(this, [this]() { service.ConfigureCache(enabledBox->isChecked(), static_cast<std::size_t>(sizeSpin->value())); }))
        {
            diskBase = service.DiskReads();
            stepLabel->setText(Q("Настройки применены."));
            RefreshView();
        }
    });

    connect(resetButton, &QPushButton::clicked, this, [this]() {
        service.ResetCache();
        diskBase = service.DiskReads();
        stepLabel->setText(Q("Кеш и статистика сброшены."));
        RefreshView();
    });

    connect(readButton, &QPushButton::clicked, this, [this]() {
        Guarded(this, [this]() {
            bool hit = false;
            const std::size_t id = static_cast<std::size_t>(idSpin->value());
            Person p = service.ReadPerson(id, hit);
            QString verdict = !service.IsCacheEnabled() ? Q("кеш выключен: чтение с диска")
                              : hit                      ? Q("ПОПАДАНИЕ: запись взята из кеша, диск не читался")
                                                         : Q("ПРОМАХ: запись прочитана с диска и положена в кеш");
            stepLabel->setText(Q("Запись ") + QString::number(id) + Q(" (") + Q(p.GetFullName()) + Q("): ") + verdict);
            RefreshView();
        });
    });

    Refresh();
}

// Настройки берутся из сервиса (при показе вкладки); таблица и статистика обновляются отдельно,
// чтобы чтение записи не сбрасывало галочку и размер, которые пользователь ещё не применил.
void CacheTab::Refresh()
{
    enabledBox->setChecked(service.IsCacheEnabled());
    if (sizeSpin->value() != static_cast<int>(service.CacheSize()))
        sizeSpin->setValue(static_cast<int>(service.CacheSize()));
    RefreshView();
}

void CacheTab::RefreshView()
{
    const std::size_t count = service.GetCount();
    idSpin->setRange(0, count > 0 ? static_cast<int>(count - 1) : 0);

    const std::size_t disk = service.DiskReads() >= diskBase ? service.DiskReads() - diskBase : 0;
    statsLabel->setText(Q("Попаданий: ") + QString::number(service.CacheHits()) + Q(", промахов: ") +
                        QString::number(service.CacheMisses()) + Q(", доля попаданий: ") + Percent(service.CacheHitRate()) +
                        Q(". В кеше ") + QString::number(service.CacheCount()) + Q(" из ") + QString::number(service.CacheSize()) +
                        Q(". Чтений диска с последнего сброса: ") + QString::number(disk) + Q("."));

    table->setRowCount(0);
    int row = 0;
    service.ForEachCached([&](const std::size_t &id, const Person &p) {
        table->insertRow(row);
        SetCell(table, row, 0, QString::number(row + 1));
        SetCell(table, row, 1, QString::number(id));
        SetCell(table, row, 2, Q(p.GetFullName()));
        SetCell(table, row, 3, QString::number(p.GetBirthYear()));
        ++row;
    });
}
