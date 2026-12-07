#include "CacheTab.hpp"
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QSpinBox>
#include <QVBoxLayout>
#include "Text.hpp"

CacheTab::CacheTab(PeopleDb &database, CachedPeople &cachedReader, QWidget *parent)
    : QWidget(parent), db(database), reader(cachedReader)
{
    auto *root = new QVBoxLayout(this);

    auto *settingsBox = new QGroupBox(Q("Размер кеша"), this);
    auto *settings = new QHBoxLayout(settingsBox);
    sizeSpin = new QSpinBox(settingsBox);
    sizeSpin->setRange(1, 1000000);
    sizeSpin->setValue(static_cast<int>(reader.GetCache().GetCapacity()));
    auto *applyButton = new QPushButton(Q("Применить и очистить"), settingsBox);
    settings->addWidget(new QLabel(Q("N:"), settingsBox));
    settings->addWidget(sizeSpin);
    settings->addWidget(applyButton);
    settings->addStretch(1);
    root->addWidget(settingsBox);

    auto *stepBox = new QGroupBox(Q("Чтение записи по номеру"), this);
    auto *step = new QHBoxLayout(stepBox);
    idSpin = new QSpinBox(stepBox);
    idSpin->setRange(0, 0);
    auto *readButton = new QPushButton(Q("Прочитать"), stepBox);
    stepLabel = new QLabel(stepBox);
    step->addWidget(new QLabel(Q("Номер:"), stepBox));
    step->addWidget(idSpin);
    step->addWidget(readButton);
    step->addWidget(stepLabel, 1);
    root->addWidget(stepBox);

    statsLabel = new QLabel(this);
    root->addWidget(statsLabel);

    root->addWidget(new QLabel(Q("Содержимое кеша: сверху самая свежая запись, снизу самая давняя."), this));
    static const char *titles[] = {"Позиция", "№ записи", "ФИО", "Год рождения"};
    table = MakeTable(this, titles);
    root->addWidget(table, 1);

    connect(applyButton, &QPushButton::clicked, this, [this]() {
        if (Guarded(this, [this]() { reader.Reset(static_cast<std::size_t>(sizeSpin->value())); }))
        {
            stepLabel->setText(Q("Кеш очищен."));
            Refresh();
        }
    });

    connect(readButton, &QPushButton::clicked, this, [this]() {
        Guarded(this, [this]() {
            bool hit = false;
            const std::size_t id = static_cast<std::size_t>(idSpin->value());
            Person p = reader.Read(id, hit);
            stepLabel->setText(Q(p.GetFullName()) + (hit ? Q(": попадание, взято из кеша") : Q(": промах, прочитано с диска")));
            Refresh();
        });
    });

    Refresh();
}

void CacheTab::Refresh()
{
    const std::size_t count = db.GetCount();
    idSpin->setRange(0, count > 0 ? static_cast<int>(count - 1) : 0);

    const auto &cache = reader.GetCache();
    statsLabel->setText(Q("Попаданий: ") + QString::number(reader.GetHits()) + Q(", промахов: ") +
                        QString::number(reader.GetMisses()) + Q(", доля попаданий: ") + Percent(reader.GetHitRate()) +
                        Q(". В кеше ") + QString::number(cache.GetCount()) + Q(" из ") + QString::number(cache.GetCapacity()));

    table->setRowCount(0);
    int row = 0;
    cache.ForEach([&](const std::size_t &id, const Person &p) {
        table->insertRow(row);
        SetCell(table, row, 0, QString::number(row + 1));
        SetCell(table, row, 1, QString::number(id));
        SetCell(table, row, 2, Q(p.GetFullName()));
        SetCell(table, row, 3, QString::number(p.GetBirthYear()));
        ++row;
    });
}
