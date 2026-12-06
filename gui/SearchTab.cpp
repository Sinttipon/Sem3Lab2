#include "SearchTab.hpp"
#include <QComboBox>
#include <QDialog>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QSpinBox>
#include <QVBoxLayout>
#include <chrono>
#include "Text.hpp"

namespace
{
constexpr std::size_t kMaxRows = 2000; // сколько найденных людей показывать в таблице
constexpr std::size_t kMaxIndexRows = 20000;
} // namespace

SearchTab::SearchTab(SearchService &svc, QWidget *parent) : QWidget(parent), service(svc)
{
    auto *root = new QVBoxLayout(this);

    auto *queryBox = new QGroupBox(Q("Поиск по значению атрибута"), this);
    auto *queryLayout = new QVBoxLayout(queryBox);

    auto *row1 = new QHBoxLayout();
    attributeCombo = new QComboBox(queryBox);
    const AttributeKind kinds[] = {AttributeKind::LastName, AttributeKind::FullName, AttributeKind::AgeAtYear,
                                   AttributeKind::NameLastYear};
    for (AttributeKind kind : kinds)
        attributeCombo->addItem(Q(AttributeTitle(kind)), static_cast<int>(kind));
    yearLabel = new QLabel(Q("на год:"), queryBox);
    yearSpin = new QSpinBox(queryBox);
    yearSpin->setRange(1900, 2200);
    yearSpin->setValue(service.GetAgeYear());
    row1->addWidget(new QLabel(Q("Атрибут:"), queryBox));
    row1->addWidget(attributeCombo, 1);
    row1->addWidget(yearLabel);
    row1->addWidget(yearSpin);
    queryLayout->addLayout(row1);

    auto *row2 = new QHBoxLayout();
    valueEdit = new QLineEdit(queryBox);
    auto *findButton = new QPushButton(Q("Найти"), queryBox);
    row2->addWidget(new QLabel(Q("Значение:"), queryBox));
    row2->addWidget(valueEdit, 1);
    row2->addWidget(findButton);
    queryLayout->addLayout(row2);

    resultLabel = new QLabel(queryBox);
    queryLayout->addWidget(resultLabel);
    root->addWidget(queryBox);

    static const char *titles[] = {"№ записи", "ФИО", "Год рождения", "Откуда прочитано"};
    table = MakeTable(this, titles);
    root->addWidget(table, 1);

    auto *indexBox = new QGroupBox(Q("Индекс по выбранному атрибуту"), this);
    auto *indexLayout = new QHBoxLayout(indexBox);
    indexLabel = new QLabel(indexBox);
    indexLabel->setWordWrap(true);
    auto *keysButton = new QPushButton(Q("Показать значения индекса…"), indexBox);
    indexLayout->addWidget(indexLabel, 1);
    indexLayout->addWidget(keysButton);
    root->addWidget(indexBox);

    connect(attributeCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this](int) { OnAttributeChanged(); });
    connect(findButton, &QPushButton::clicked, this, [this]() { RunSearch(); });
    connect(valueEdit, &QLineEdit::returnPressed, this, [this]() { RunSearch(); });
    connect(keysButton, &QPushButton::clicked, this, [this]() { ShowIndexKeys(); });
    connect(yearSpin, &QSpinBox::editingFinished, this, [this]() {
        if (yearSpin->value() == service.GetAgeYear())
            return;
        WaitCursor wait;
        Guarded(this, [this]() { service.SetAgeYear(yearSpin->value()); });
        UpdateIndexInfo();
    });

    OnAttributeChanged();
}

AttributeKind SearchTab::CurrentKind() const
{
    return static_cast<AttributeKind>(attributeCombo->currentData().toInt());
}

void SearchTab::OnAttributeChanged()
{
    const AttributeKind kind = CurrentKind();
    valueEdit->setPlaceholderText(Q("например: ") + Q(AttributeHint(kind)));
    const bool age = kind == AttributeKind::AgeAtYear;
    yearLabel->setVisible(age);
    yearSpin->setVisible(age);
    UpdateIndexInfo();
}

void SearchTab::Refresh()
{
    yearSpin->setValue(service.GetAgeYear());
    UpdateIndexInfo();
}

void SearchTab::UpdateIndexInfo()
{
    if (!service.IsOpen())
    {
        indexLabel->setText(Q("Файл не открыт."));
        return;
    }
    const IndexInfo info = service.GetIndexInfo(CurrentKind());
    indexLabel->setText(Q("Различных значений: ") + QString::number(info.keyCount) + Q(". Хеш-таблица: корзин ") +
                        QString::number(info.tableCapacity) + Q(", занято ") + QString::number(info.usedBuckets) +
                        Q(", самая длинная цепочка ") + QString::number(info.longestChain) + Q(", средняя длина цепочки ") +
                        QString::number(info.averageChain, 'f', 2) + Q(". Индексы построены за ") +
                        Seconds(service.GetLastBuildSeconds()) + Q("."));
}

void SearchTab::RunSearch()
{
    Guarded(this, [this]() {
        if (!service.IsOpen())
            throw InvalidArgument("Хранилище не открыто: создайте файл или откройте существующий на вкладке «Данные»");

        auto start = std::chrono::steady_clock::now();
        DynamicArray<std::size_t> ids = service.Find(CurrentKind(), S(valueEdit->text()));
        const double searchSeconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();

        table->setRowCount(0);
        std::size_t shown = 0, fromCache = 0;
        start = std::chrono::steady_clock::now();
        for (std::size_t i = 0; i < ids.GetLength() && shown < kMaxRows; ++i, ++shown)
        {
            bool hit = false;
            Person p = service.ReadPerson(ids[i], hit); // через кеш, если он включён
            if (hit)
                ++fromCache;
            table->insertRow(static_cast<int>(shown));
            SetCell(table, static_cast<int>(shown), 0, QString::number(ids[i]));
            SetCell(table, static_cast<int>(shown), 1, Q(p.GetFullName()));
            SetCell(table, static_cast<int>(shown), 2, QString::number(p.GetBirthYear()));
            SetCell(table, static_cast<int>(shown), 3, hit ? Q("кеш") : Q("диск"));
        }
        const double readSeconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();

        QString text = Q("Найдено: ") + QString::number(ids.GetLength()) + Q(". Поиск по индексу: ") +
                       QString::number(searchSeconds * 1e6, 'f', 1) + Q(" мкс. Чтение записей: ") + Seconds(readSeconds) +
                       Q(", из кеша ") + QString::number(fromCache) + Q(" из ") + QString::number(shown);
        if (ids.GetLength() > shown)
            text += Q(" (показаны первые ") + QString::number(shown) + Q(")");
        resultLabel->setText(text);
    });
}

void SearchTab::ShowIndexKeys()
{
    Guarded(this, [this]() {
        if (!service.IsOpen())
            throw InvalidArgument("Хранилище не открыто");
        QDialog dialog(this);
        dialog.setWindowTitle(Q("Значения индекса: ") + Q(AttributeTitle(CurrentKind())));
        dialog.resize(520, 480);
        auto *layout = new QVBoxLayout(&dialog);
        static const char *titles[] = {"Значение атрибута", "Записей"};
        QTableWidget *keys = MakeTable(&dialog, titles);
        std::size_t total = 0;
        int row = 0;
        service.ForEachIndexKey(CurrentKind(), [&](const std::string &key, std::size_t count) {
            ++total;
            if (static_cast<std::size_t>(row) >= kMaxIndexRows)
                return;
            keys->insertRow(row);
            SetCell(keys, row, 0, Q(key));
            SetCell(keys, row, 1, QString::number(count));
            ++row;
        });
        layout->addWidget(new QLabel(Q("Порядок определяется хеш-таблицей, а не алфавитом. Значений: ") + QString::number(total) +
                                     (total > kMaxIndexRows ? Q(" (показаны первые ") + QString::number(kMaxIndexRows) + Q(")") : QString()),
                                     &dialog));
        layout->addWidget(keys, 1);
        dialog.exec();
    });
}
