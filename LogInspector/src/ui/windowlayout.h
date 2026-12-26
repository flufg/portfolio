#pragma once

#include <QString>

class QWidget;
class QComboBox;
class QLabel;
class QLineEdit;
class QProgressBar;
class QPushButton;
class QStackedWidget;
class QTableView;

namespace inspector {

class TableModel;

struct WindowLayout {
    QPushButton *open;
    QPushButton *sample;
    QPushButton *exportRows;
    QPushButton *clear;
    QPushButton *regex;
    QPushButton *cancel;
    QComboBox *scope;
    QLineEdit *query;
    QProgressBar *progress;
    QLabel *total;
    QLabel *matches;
    QLabel *duration;
    QLabel *filename;
    QLabel *status;
    QLabel *rowInfo;
    QTableView *table;
    QStackedWidget *pages;
    QLabel *emptyTitle;
    QLabel *emptyCaption;
    QLabel *emptyIcon;

    void setup(QWidget *root, TableModel *model);
    void configureColumns(const TableModel &model);
    void updateResults(const TableModel &model);
    void setStatus(const QString &message, bool error = false);
};

} // namespace inspector
