#include "mainwindow.hpp"
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QFormLayout>
#include <QGroupBox>
#include <QMessageBox>
#include <QHeaderView>

MainWindow::MainWindow(QWidget *parent) : QMainWindow(parent)
{
    setWindowTitle("Индексирование и LRU-кеш");
    resize(1000, 700);

    QWidget *central = new QWidget(this);
    setCentralWidget(central);

    QGroupBox *inputGroup = new QGroupBox("Добавление человека", central);
    QFormLayout *inputLayout = new QFormLayout(inputGroup);
    m_firstNameEdit = new QLineEdit();
    m_middleNameEdit = new QLineEdit();
    m_lastNameEdit = new QLineEdit();
    m_yearSpin = new QSpinBox();
    m_yearSpin->setRange(1900, 2100);
    m_yearSpin->setValue(2000);

    inputLayout->addRow("Имя:", m_firstNameEdit);
    inputLayout->addRow("Отчество:", m_middleNameEdit);
    inputLayout->addRow("Фамилия:", m_lastNameEdit);
    inputLayout->addRow("Год рождения:", m_yearSpin);

    QPushButton *addBtn = new QPushButton("Добавить");
    inputLayout->addRow(addBtn);
    connect(addBtn, &QPushButton::clicked, this, &MainWindow::onAddPerson);

    QGroupBox *fileGroup = new QGroupBox("Файл и кеш", central);
    QFormLayout *fileLayout = new QFormLayout(fileGroup);
    m_pathEdit = new QLineEdit("data.bin");
    m_cacheSizeSpin = new QSpinBox();
    m_cacheSizeSpin->setRange(1, 1000);
    m_cacheSizeSpin->setValue(10);

    fileLayout->addRow("Путь к файлу:", m_pathEdit);
    fileLayout->addRow("Размер кеша:", m_cacheSizeSpin);

    QPushButton *createBtn = new QPushButton("Создать/Открыть");
    QPushButton *indexBtn = new QPushButton("Построить индекс");
    QPushButton *clearBtn = new QPushButton("Очистить всё");
    fileLayout->addRow(createBtn);
    fileLayout->addRow(indexBtn);
    fileLayout->addRow(clearBtn);

    connect(createBtn, &QPushButton::clicked, this, &MainWindow::onCreateFile);
    connect(indexBtn, &QPushButton::clicked, this, &MainWindow::onBuildIndex);
    connect(clearBtn, &QPushButton::clicked, this, &MainWindow::onClearAll);

    QGroupBox *searchGroup = new QGroupBox("Поиск по фамилии", central);
    QHBoxLayout *searchLayout = new QHBoxLayout(searchGroup);
    m_searchEdit = new QLineEdit();
    QPushButton *searchBtn = new QPushButton("Найти");
    searchLayout->addWidget(new QLabel("Фамилия:"));
    searchLayout->addWidget(m_searchEdit);
    searchLayout->addWidget(searchBtn);
    connect(searchBtn, &QPushButton::clicked, this, &MainWindow::onSearch);

    m_resultTable = new QTableWidget(0, 4);
    m_resultTable->setHorizontalHeaderLabels({"Имя", "Отчество", "Фамилия", "Год"});
    m_resultTable->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);

    m_cacheTable = new QTableWidget(0, 3);
    m_cacheTable->setHorizontalHeaderLabels({"Ключ (ID)", "Фамилия", "Имя"});
    m_cacheTable->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);

    m_logEdit = new QTextEdit();
    m_logEdit->setReadOnly(true);

    QHBoxLayout *topLayout = new QHBoxLayout();
    topLayout->addWidget(inputGroup);
    topLayout->addWidget(fileGroup);

    QVBoxLayout *mainLayout = new QVBoxLayout(central);
    mainLayout->addLayout(topLayout);
    mainLayout->addWidget(searchGroup);
    mainLayout->addWidget(new QLabel("Результаты поиска:"));
    mainLayout->addWidget(m_resultTable);
    mainLayout->addWidget(new QLabel("Содержимое кеша (от свежих к давним):"));
    mainLayout->addWidget(m_cacheTable);
    mainLayout->addWidget(new QLabel("Лог:"));
    mainLayout->addWidget(m_logEdit);
}

MainWindow::~MainWindow() = default;

void MainWindow::onCreateFile()
{
    try
    {
        m_file = std::make_unique<PersonFile>(m_pathEdit->text().toStdString(), PersonFile::Mode::Create);
        m_reader = std::make_unique<CachedReader<std::size_t, Person, PersonFile>>(*m_file, m_cacheSizeSpin->value());
        m_index.reset();
        m_logEdit->append("Файл создан: " + m_pathEdit->text());
    }
    catch (const std::exception &e)
    {
        QMessageBox::critical(this, "Ошибка", e.what());
    }
}

void MainWindow::onAddPerson()
{
    if (!m_file)
    {
        QMessageBox::warning(this, "Ошибка", "Сначала создайте файл!");
        return;
    }
    try
    {
        Person p(
            m_firstNameEdit->text().toStdString(),
            m_middleNameEdit->text().toStdString(),
            m_lastNameEdit->text().toStdString(),
            m_yearSpin->value());
        auto id = m_file->Append(p);
        m_logEdit->append(QString("Добавлен: %1 %2 %3, ID=%4")
                              .arg(QString::fromStdString(p.GetFirstName()))
                              .arg(QString::fromStdString(p.GetMiddleName()))
                              .arg(QString::fromStdString(p.GetLastName()))
                              .arg(id));
        updateCacheTable();
    }
    catch (const std::exception &e)
    {
        QMessageBox::critical(this, "Ошибка", e.what());
    }
}

void MainWindow::onBuildIndex()
{
    if (!m_file)
    {
        QMessageBox::warning(this, "Ошибка", "Нет файла!");
        return;
    }
    try
    {
        m_index = std::make_unique<AttributeIndex<Person, std::string>>(
            [](const Person &p)
            { return p.GetLastName(); });
        m_index->Build(m_file->GetCount(), [this](std::size_t i)
                       { return m_file->Read(i); });
        m_logEdit->append(QString("Индекс построен. Уникальных фамилий: %1").arg(m_index->GetKeyCount()));
    }
    catch (const std::exception &e)
    {
        QMessageBox::critical(this, "Ошибка", e.what());
    }
}

void MainWindow::onSearch()
{
    if (!m_index || !m_reader)
    {
        QMessageBox::warning(this, "Ошибка", "Сначала создайте файл и постройте индекс!");
        return;
    }
    std::string query = m_searchEdit->text().toStdString();
    auto refs = m_index->Lookup(query);
    m_resultTable->setRowCount(0);

    if (!refs)
    {
        m_logEdit->append("Ничего не найдено по запросу: " + QString::fromStdString(query));
        return;
    }

    for (std::size_t i = 0; i < refs->GetLength(); ++i)
    {
        Person p = m_reader->Read((*refs)[i]);
        int row = m_resultTable->rowCount();
        m_resultTable->insertRow(row);
        m_resultTable->setItem(row, 0, new QTableWidgetItem(QString::fromStdString(p.GetFirstName())));
        m_resultTable->setItem(row, 1, new QTableWidgetItem(QString::fromStdString(p.GetMiddleName())));
        m_resultTable->setItem(row, 2, new QTableWidgetItem(QString::fromStdString(p.GetLastName())));
        m_resultTable->setItem(row, 3, new QTableWidgetItem(QString::number(p.GetBirthYear())));
    }
    m_logEdit->append(QString("Найдено: %1. Попадания: %2, Промахи: %3")
                          .arg(refs->GetLength())
                          .arg(m_reader->GetHits())
                          .arg(m_reader->GetMisses()));
    updateCacheTable();
}

void MainWindow::onClearAll()
{
    m_file.reset();
    m_index.reset();
    m_reader.reset();
    m_resultTable->setRowCount(0);
    m_cacheTable->setRowCount(0);
    m_logEdit->clear();
    m_logEdit->append("Всё очищено.");
}

void MainWindow::updateCacheTable()
{
    m_cacheTable->setRowCount(0);
    if (!m_reader)
        return;

    m_reader->GetCache().ForEach([this](const std::size_t &key, const Person &p)
                                 {
        int row = m_cacheTable->rowCount();
        m_cacheTable->insertRow(row);
        m_cacheTable->setItem(row, 0, new QTableWidgetItem(QString::number(key)));
        m_cacheTable->setItem(row, 1, new QTableWidgetItem(QString::fromStdString(p.GetLastName())));
        m_cacheTable->setItem(row, 2, new QTableWidgetItem(QString::fromStdString(p.GetFirstName()))); });
}