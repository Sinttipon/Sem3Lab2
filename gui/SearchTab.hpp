#pragma once
#include <QWidget>
#include "SearchService.hpp"

class QComboBox;
class QLabel;
class QLineEdit;
class QSpinBox;
class QTableWidget;

// Вкладка «Поиск»: поиск людей по значению атрибута через индекс, сведения об индексе.
class SearchTab : public QWidget
{
    Q_OBJECT

    SearchService &service;
    QComboBox *attributeCombo;
    QLabel *yearLabel;
    QSpinBox *yearSpin;
    QLineEdit *valueEdit;
    QLabel *resultLabel;
    QLabel *indexLabel;
    QTableWidget *table;

    AttributeKind CurrentKind() const;
    void OnAttributeChanged();
    void RunSearch();
    void ShowIndexKeys();
    void UpdateIndexInfo();

public:
    explicit SearchTab(SearchService &svc, QWidget *parent = nullptr);
    void Refresh();
};
