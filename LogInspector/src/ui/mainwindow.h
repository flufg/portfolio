#pragma once

#include "windowlayout.h"
#include "model/tablemodel.h"
#include "worker/tasks.h"

#include <QMainWindow>
#include <QTimer>

namespace inspector {

class Worker;

class MainWindow final : public QMainWindow {
public:
    explicit MainWindow(QWidget *parent = nullptr);
    void openFile(const QString &path);
    void exportFile(const QString &path);

protected:
    void closeEvent(QCloseEvent *event) override;
    void dragEnterEvent(QDragEnterEvent *event) override;
    void dropEvent(QDropEvent *event) override;

private:
    void chooseInput();
    void chooseExport();
    void start(Task task);
    void finish(Worker *job);
    void cancel();
    void refreshActions();
    void editFilter();
    void runFilter();
    void restoreFilter(const Filter &filter);
    void acceptData(const Result &result, const QString &name);

    WindowLayout ui_;
    TableModel model_;
    QTimer debounce_;
    Worker *worker_ = nullptr;
    Filter applied_;
    bool obsolete_ = false;
    bool invalid_ = false;
    bool closing_ = false;
};

} // namespace inspector
