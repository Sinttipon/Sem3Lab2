#include "SearchTab.hpp"
#include <QDialog>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QVBoxLayout>
#include <chrono>
#include "Text.hpp"

SearchTab::SearchTab(PeopleDb &database, CachedPeople &cachedReader, QWidget *parent)
    : QWidget(parent), db(database), reader(cachedReader)
{
    auto *root = new QVBoxLayout(this);

    auto *queryBox = new QGroupBox(Q("Поиск по фамилии"), this);
    auto *queryLayout = new QVBoxLayout(queryBox);
    auto *row = new QHBoxLayout();
    valueEdit = new QLineEdit(queryBox);
    valueEdit->setPlaceholderText(Q("например: Сидоров"));
    auto *findButton = new QPushButton(Q("Найти"), queryBox);
    row->addWidget(new QLabel(Q("Фамилия:"), queryBox));
    row->addWidget(valueEdit, 1);
    row->addWidget(findButton);
    queryLayout->addLayout(row);
    resultLabel = new QLabel(queryBox);
    queryLayout->addWidget(resultLabel);
    root->addWidget(queryBox);

    static const char *titles[] = {"№", "ФИО", "Год рождения", "Откуда"};
    table = MakeTable(this, titles);
    root->addWidget(table, 1);

    auto *indexBox = new QGroupBox(Q("Индекс по фамилии"), this);
    auto *indexLayout = new QHBoxLayout(indexBox);
    indexLabel = new QLabel(indexBox);
    auto *showButton = new QPushButton(Q("Показать индекс…"), indexBox);
    indexLayout->addWidget(indexLabel, 1);
    indexLayout->addWidget(showButton);
    root->addWidget(indexBox);

    connect(findButton, &QPushButton::clicked, this, [this]() { RunSearch(); });
    connect(valueEdit, &QLineEdit::returnPressed, this, [this]() { RunSearch(); });
    connect(showButton, &QPushButton::clicked, this, [this]() { ShowIndex(); });

    Refresh();
}

void SearchTab::Refresh()
{
    indexLabel->setText(Q("Разных фамилий: ") + QString::number(db.GetIndex().GetCount()) + Q(", корзин хеш-таблицы: ") +
                        QString::number(db.GetIndex().GetCapacity()));
}

void SearchTab::RunSearch()
{
    Guarded(this, [this]() {
        if (!db.IsOpen())
            throw InvalidArgument("файл не открыт");

        auto start = std::chrono::steady_clock::now();
        const DynamicArray<std::size_t> *ids = db.FindByLastName(S(valueEdit->text().trimmed()));
        const double searchSeconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();

        table->setRowCount(0);
        const std::size_t found = ids ? ids->GetLength() : 0;
        std::size_t fromCache = 0;
        for (std::size_t i = 0; i < found; ++i)
        {
            bool hit = false;
            Person p = reader.Read((*ids)[i], hit);
            if (hit)
                ++fromCache;
            const int line = static_cast<int>(i);
            table->insertRow(line);
            SetCell(table, line, 0, QString::number((*ids)[i]));
            SetCell(table, line, 1, Q(p.GetFullName()));
            SetCell(table, line, 2, QString::number(p.GetBirthYear()));
            SetCell(table, line, 3, hit ? Q("кеш") : Q("диск"));
        }
        resultLabel->setText(Q("Найдено: ") + QString::number(found) + Q(", поиск по индексу: ") +
                             QString::number(searchSeconds * 1e6, 'f', 1) + Q(" мкс, из кеша: ") + QString::number(fromCache));
    });
}

void SearchTab::ShowIndex()
{
    QDialog dialog(this);
    dialog.setWindowTitle(Q("Индекс по фамилии"));
    dialog.resize(420, 480);
    auto *layout = new QVBoxLayout(&dialog);
    static const char *titles[] = {"Фамилия", "Записей"};
    QTableWidget *keys = MakeTable(&dialog, titles);
    auto it = db.GetIndex().GetIterator();
    int line = 0;
    while (it->Next())
    {
        auto item = it->GetCurrentItem();
        keys->insertRow(line);
        SetCell(keys, line, 0, Q(item.first));
        SetCell(keys, line, 1, QString::number(item.second.GetLength()));
        ++line;
    }
    layout->addWidget(keys, 1);
    dialog.exec();
}
