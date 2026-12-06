#include "DataTab.hpp"
#include <QFileDialog>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QSignalBlocker>
#include <QVBoxLayout>
#include "Text.hpp"

DataTab::DataTab(SearchService &svc, QWidget *parent) : QWidget(parent), service(svc)
{
    auto *root = new QVBoxLayout(this);

    // --- файл ---
    auto *fileBox = new QGroupBox(Q("Файл хранилища"), this);
    auto *fileLayout = new QVBoxLayout(fileBox);
    auto *pathRow = new QHBoxLayout();
    pathEdit = new QLineEdit(Q("people.bin"), fileBox);
    auto *browse = new QPushButton(Q("Обзор…"), fileBox);
    pathRow->addWidget(new QLabel(Q("Путь:"), fileBox));
    pathRow->addWidget(pathEdit, 1);
    pathRow->addWidget(browse);
    fileLayout->addLayout(pathRow);

    auto *fileButtons = new QHBoxLayout();
    auto *createButton = new QPushButton(Q("Создать новый (старый очистится)"), fileBox);
    auto *openButton = new QPushButton(Q("Открыть существующий"), fileBox);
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
    auto *genButton = new QPushButton(Q("Сгенерировать и добавить"), fileBox);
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

    // --- ручной ввод ---
    auto *addBox = new QGroupBox(Q("Добавить человека вручную"), this);
    auto *addRow = new QHBoxLayout(addBox);
    firstEdit = new QLineEdit(addBox);
    firstEdit->setPlaceholderText(Q("Имя"));
    middleEdit = new QLineEdit(addBox);
    middleEdit->setPlaceholderText(Q("Отчество (можно пустое)"));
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

    // --- просмотр ---
    auto *viewBox = new QGroupBox(Q("Записи в файле"), this);
    auto *viewLayout = new QVBoxLayout(viewBox);
    static const char *titles[] = {"№ записи", "Имя", "Отчество", "Фамилия", "Год рождения"};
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
        QString path = QFileDialog::getSaveFileName(this, Q("Файл хранилища"), pathEdit->text(), Q("Файлы хранилища (*.bin);;Все файлы (*)"),
                                                    nullptr, QFileDialog::DontConfirmOverwrite);
        if (!path.isEmpty())
            pathEdit->setText(path);
    });

    connect(createButton, &QPushButton::clicked, this, [this]() {
        if (Guarded(this, [this]() { service.CreateFile(S(pathEdit->text())); }))
        {
            infoLabel->setText(Q("Создан пустой файл. Сгенерируйте или добавьте людей."));
            Refresh();
            emit dataChanged();
        }
    });

    connect(openButton, &QPushButton::clicked, this, [this]() {
        WaitCursor wait;
        if (Guarded(this, [this]() { service.OpenFile(S(pathEdit->text())); }))
        {
            infoLabel->setText(Q("Открыт файл: записей ") + QString::number(service.GetCount()) + Q(", индексы построены за ") +
                               Seconds(service.GetLastBuildSeconds()));
            Refresh();
            emit dataChanged();
        }
    });

    connect(genButton, &QPushButton::clicked, this, [this]() {
        WaitCursor wait;
        double seconds = 0.0;
        if (Guarded(this, [&]() { seconds = service.Generate(static_cast<std::size_t>(countSpin->value()),
                                                                static_cast<std::uint64_t>(seedSpin->value())); }))
        {
            infoLabel->setText(Q("Добавлено ") + QString::number(countSpin->value()) + Q(" людей за ") + Seconds(seconds) +
                               Q(" (вместе с индексацией). Всего записей: ") + QString::number(service.GetCount()));
            Refresh();
            emit dataChanged();
        }
    });

    connect(addButton, &QPushButton::clicked, this, [this]() {
        if (Guarded(this, [this]() {
                if (lastEdit->text().trimmed().isEmpty() || firstEdit->text().trimmed().isEmpty())
                    throw InvalidArgument("Имя и фамилия не могут быть пустыми");
                service.AddPerson(Person(S(firstEdit->text().trimmed()), S(middleEdit->text().trimmed()),
                                         S(lastEdit->text().trimmed()), yearSpin->value()));
            }))
        {
            infoLabel->setText(Q("Человек добавлен. Всего записей: ") + QString::number(service.GetCount()));
            Refresh();
            pageSpin->setValue(pageSpin->maximum()); // показать последнюю страницу с новой записью
            emit dataChanged();
        }
    });

    connect(pageSpin, QOverload<int>::of(&QSpinBox::valueChanged), this, [this](int) { FillPage(); });
}

void DataTab::Refresh()
{
    const std::size_t count = service.GetCount();
    const int pages = static_cast<int>((count + kPageSize - 1) / kPageSize);
    {
        QSignalBlocker blocker(pageSpin);
        pageSpin->setRange(1, pages < 1 ? 1 : pages);
    }
    pageLabel->setText(Q("из ") + QString::number(pages < 1 ? 1 : pages) + Q(" (записей: ") + QString::number(count) + Q(")"));
    FillPage();
}

void DataTab::FillPage()
{
    table->setRowCount(0);
    if (!service.IsOpen())
        return;
    const std::size_t count = service.GetCount();
    const std::size_t first = static_cast<std::size_t>(pageSpin->value() - 1) * kPageSize;
    Guarded(this, [&]() {
        int row = 0;
        for (std::size_t id = first; id < count && id < first + kPageSize; ++id, ++row)
        {
            Person p = service.ReadDirect(id);
            table->insertRow(row);
            SetCell(table, row, 0, QString::number(id));
            SetCell(table, row, 1, Q(p.GetFirstName()));
            SetCell(table, row, 2, Q(p.GetMiddleName()));
            SetCell(table, row, 3, Q(p.GetLastName()));
            SetCell(table, row, 4, QString::number(p.GetBirthYear()));
        }
    });
}
