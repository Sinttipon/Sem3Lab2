#include "DataTab.hpp"
#include <QFileDialog>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QSignalBlocker>
#include <QSpinBox>
#include <QVBoxLayout>
#include <chrono>
#include "Text.hpp"

DataTab::DataTab(PeopleDb &database, CachedPeople &cachedReader, QWidget *parent)
    : QWidget(parent), db(database), reader(cachedReader)
{
    auto *root = new QVBoxLayout(this);

    auto *fileBox = new QGroupBox(Q("Файл с людьми"), this);
    auto *fileLayout = new QVBoxLayout(fileBox);
    auto *pathRow = new QHBoxLayout();
    pathEdit = new QLineEdit(Q("people.bin"), fileBox);
    auto *browse = new QPushButton(Q("Обзор…"), fileBox);
    pathRow->addWidget(new QLabel(Q("Путь:"), fileBox));
    pathRow->addWidget(pathEdit, 1);
    pathRow->addWidget(browse);
    fileLayout->addLayout(pathRow);

    auto *fileButtons = new QHBoxLayout();
    auto *createButton = new QPushButton(Q("Создать новый"), fileBox);
    auto *openButton = new QPushButton(Q("Открыть"), fileBox);
    fileButtons->addWidget(createButton);
    fileButtons->addWidget(openButton);
    fileButtons->addStretch(1);
    fileLayout->addLayout(fileButtons);

    auto *genRow = new QHBoxLayout();
    countSpin = new QSpinBox(fileBox);
    countSpin->setRange(1, 1000000);
    countSpin->setValue(10000);
    seedSpin = new QSpinBox(fileBox);
    seedSpin->setRange(0, 2000000000);
    seedSpin->setValue(1);
    auto *genButton = new QPushButton(Q("Сгенерировать"), fileBox);
    genRow->addWidget(new QLabel(Q("Людей:"), fileBox));
    genRow->addWidget(countSpin);
    genRow->addWidget(new QLabel(Q("Seed:"), fileBox));
    genRow->addWidget(seedSpin);
    genRow->addWidget(genButton);
    genRow->addStretch(1);
    fileLayout->addLayout(genRow);

    infoLabel = new QLabel(Q("Файл не открыт."), fileBox);
    fileLayout->addWidget(infoLabel);
    root->addWidget(fileBox);

    auto *addBox = new QGroupBox(Q("Добавить человека"), this);
    auto *addRow = new QHBoxLayout(addBox);
    firstEdit = new QLineEdit(addBox);
    firstEdit->setPlaceholderText(Q("Имя"));
    middleEdit = new QLineEdit(addBox);
    middleEdit->setPlaceholderText(Q("Отчество"));
    lastEdit = new QLineEdit(addBox);
    lastEdit->setPlaceholderText(Q("Фамилия"));
    yearSpin = new QSpinBox(addBox);
    yearSpin->setRange(1850, 2100);
    yearSpin->setValue(2000);
    auto *addButton = new QPushButton(Q("Добавить"), addBox);
    addRow->addWidget(firstEdit);
    addRow->addWidget(middleEdit);
    addRow->addWidget(lastEdit);
    addRow->addWidget(new QLabel(Q("Год:"), addBox));
    addRow->addWidget(yearSpin);
    addRow->addWidget(addButton);
    root->addWidget(addBox);

    auto *viewBox = new QGroupBox(Q("Записи в файле"), this);
    auto *viewLayout = new QVBoxLayout(viewBox);
    static const char *titles[] = {"№", "Имя", "Отчество", "Фамилия", "Год рождения"};
    table = MakeTable(viewBox, titles);
    viewLayout->addWidget(table, 1);
    auto *pager = new QHBoxLayout();
    pageSpin = new QSpinBox(viewBox);
    pageSpin->setRange(1, 1);
    pageLabel = new QLabel(viewBox);
    pager->addWidget(new QLabel(Q("Страница:"), viewBox));
    pager->addWidget(pageSpin);
    pager->addWidget(pageLabel);
    pager->addStretch(1);
    viewLayout->addLayout(pager);
    root->addWidget(viewBox, 1);

    connect(browse, &QPushButton::clicked, this, [this]() {
        QString path = QFileDialog::getSaveFileName(this, Q("Файл"), pathEdit->text(), Q("*.bin"), nullptr,
                                                    QFileDialog::DontConfirmOverwrite);
        if (!path.isEmpty())
            pathEdit->setText(path);
    });

    connect(createButton, &QPushButton::clicked, this, [this]() {
        if (Guarded(this, [this]() { db.Create(S(pathEdit->text())); }))
            AfterOpen(Q("Создан пустой файл."));
    });

    connect(openButton, &QPushButton::clicked, this, [this]() {
        WaitCursor wait;
        if (Guarded(this, [this]() { db.Open(S(pathEdit->text())); }))
            AfterOpen(Q("Открыт файл, записей: ") + QString::number(db.GetCount()));
    });

    connect(genButton, &QPushButton::clicked, this, [this]() {
        WaitCursor wait;
        auto start = std::chrono::steady_clock::now();
        if (Guarded(this, [this]() {
                Rng rng(static_cast<std::uint64_t>(seedSpin->value()));
                for (int i = 0; i < countSpin->value(); ++i)
                    db.Add(RandomPerson(rng));
            }))
        {
            double seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
            infoLabel->setText(Q("Добавлено ") + QString::number(countSpin->value()) + Q(" за ") + Seconds(seconds) +
                               Q(". Всего записей: ") + QString::number(db.GetCount()));
            Refresh();
            emit dataChanged();
        }
    });

    connect(addButton, &QPushButton::clicked, this, [this]() {
        if (Guarded(this, [this]() {
                if (firstEdit->text().trimmed().isEmpty() || lastEdit->text().trimmed().isEmpty())
                    throw InvalidArgument("имя и фамилия не могут быть пустыми");
                db.Add(Person(S(firstEdit->text().trimmed()), S(middleEdit->text().trimmed()), S(lastEdit->text().trimmed()),
                              yearSpin->value()));
            }))
        {
            infoLabel->setText(Q("Добавлен. Всего записей: ") + QString::number(db.GetCount()));
            Refresh();
            pageSpin->setValue(pageSpin->maximum());
            emit dataChanged();
        }
    });

    connect(pageSpin, QOverload<int>::of(&QSpinBox::valueChanged), this, [this](int) { FillPage(); });
}

void DataTab::AfterOpen(const QString &message)
{
    Guarded(this, [this]() { reader.Reset(reader.GetCache().GetCapacity()); });
    infoLabel->setText(message);
    Refresh();
    emit dataChanged();
}

void DataTab::Refresh()
{
    const std::size_t count = db.GetCount();
    const int pages = count == 0 ? 1 : static_cast<int>((count + kPageSize - 1) / kPageSize);
    {
        QSignalBlocker blocker(pageSpin);
        pageSpin->setRange(1, pages);
    }
    pageLabel->setText(Q("из ") + QString::number(pages));
    FillPage();
}

void DataTab::FillPage()
{
    table->setRowCount(0);
    if (!db.IsOpen())
        return;
    const std::size_t first = static_cast<std::size_t>(pageSpin->value() - 1) * kPageSize;
    Guarded(this, [&]() {
        int row = 0;
        for (std::size_t id = first; id < db.GetCount() && id < first + kPageSize; ++id, ++row)
        {
            Person p = db.Read(id);
            table->insertRow(row);
            SetCell(table, row, 0, QString::number(id));
            SetCell(table, row, 1, Q(p.GetFirstName()));
            SetCell(table, row, 2, Q(p.GetMiddleName()));
            SetCell(table, row, 3, Q(p.GetLastName()));
            SetCell(table, row, 4, QString::number(p.GetBirthYear()));
        }
    });
}
