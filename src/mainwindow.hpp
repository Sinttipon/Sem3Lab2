#pragma once
#include <QMainWindow>
#include <QTableWidget>
#include <QTextEdit>
#include <QLineEdit>
#include <QSpinBox>
#include <QPushButton>
#include <QLabel>
#include <memory>
#include "PersonFile.hpp"
#include "AttributeIndex.hpp"
#include "CachedReader.hpp"
#include "LRUCache.hpp"

class MainWindow : public QMainWindow
{
    Q_OBJECT
public:
    MainWindow(QWidget *parent = nullptr);
    ~MainWindow();

private slots:
    void onCreateFile();
    void onAddPerson();
    void onBuildIndex();
    void onSearch();
    void onClearAll();

private:
    void updateCacheTable();

    std::unique_ptr<PersonFile> m_file;
    std::unique_ptr<AttributeIndex<Person, std::string>> m_index;
    std::unique_ptr<CachedReader<std::size_t, Person, PersonFile>> m_reader;

    QLineEdit *m_pathEdit;
    QLineEdit *m_firstNameEdit;
    QLineEdit *m_middleNameEdit;
    QLineEdit *m_lastNameEdit;
    QSpinBox *m_yearSpin;
    QSpinBox *m_cacheSizeSpin;
    QLineEdit *m_searchEdit;
    QTableWidget *m_resultTable;
    QTableWidget *m_cacheTable;
    QTextEdit *m_logEdit;
};