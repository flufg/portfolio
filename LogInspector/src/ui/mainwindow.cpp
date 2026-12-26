#include "mainwindow.h"
#include "worker/worker.h"

#include <QCloseEvent>
#include <QComboBox>
#include <QDir>
#include <QDragEnterEvent>
#include <QFileDialog>
#include <QFileInfo>
#include <QLabel>
#include <QLineEdit>
#include <QLocale>
#include <QMimeData>
#include <QProgressBar>
#include <QPushButton>
#include <QShortcut>
#include <QSignalBlocker>
#include <QTableView>
#include <QThreadPool>
#include <QUrl>

namespace inspector {
namespace {

bool supported(const QString &path) {
    const auto suffix = QFileInfo(path).suffix().toLower();
    return suffix == "log" || suffix == "csv";
}

QString droppedFile(const QMimeData *data) {
    const auto urls = data->urls();
    if (urls.size() != 1 || !urls.first().isLocalFile()) return {};
    const QString path = urls.first().toLocalFile();
    return supported(path) ? path : QString{};
}

QString taskLabel(Operation operation) {
    switch (operation) {
    case Operation::Load: return "Reading file…";
    case Operation::Sample: return "Generating 100,000 rows…";
    case Operation::Filter: return "Filtering rows…";
    case Operation::ExportCsv: return "Writing CSV…";
    case Operation::ExportJson: return "Writing JSON…";
    }
    return {};
}

} // namespace

MainWindow::MainWindow(QWidget *parent) : QMainWindow(parent) {
    setWindowTitle("Log Inspector");
    setAcceptDrops(true);
    resize(1230,795);
    setMinimumSize(860,510);
    setCentralWidget(new QWidget);
    ui_.setup(centralWidget(), &model_);
    debounce_.setSingleShot(true);
    debounce_.setInterval(140);
    connect(&debounce_, &QTimer::timeout, this, &MainWindow::runFilter);
    connect(ui_.open, &QPushButton::clicked, this, &MainWindow::chooseInput);
    connect(ui_.sample, &QPushButton::clicked, this, [this] {
        start(Task(Operation::Sample));
    });
    connect(ui_.exportRows, &QPushButton::clicked, this, &MainWindow::chooseExport);
    connect(ui_.cancel, &QPushButton::clicked, this, &MainWindow::cancel);
    connect(ui_.query, &QLineEdit::textChanged, this, &MainWindow::editFilter);
    connect(ui_.scope, &QComboBox::currentIndexChanged, this, &MainWindow::editFilter);
    connect(ui_.regex, &QPushButton::toggled, this, &MainWindow::editFilter);
    connect(ui_.clear, &QPushButton::clicked, this, [this] {
        restoreFilter({});
        editFilter();
        ui_.query->setFocus();
    });
    new QShortcut(QKeySequence::Open, this, [this] { ui_.open->click(); });
    new QShortcut(QKeySequence::Find, this, [this] {
        ui_.query->setFocus();
        ui_.query->selectAll();
    });
    new QShortcut(QKeySequence(Qt::Key_Escape), this, [this] {
        if (worker_) cancel();
        else if (ui_.clear->isEnabled()) ui_.clear->click();
    });
    refreshActions();
}

void MainWindow::chooseInput() {
    const auto path = QFileDialog::getOpenFileName(this, "Open a log or CSV", {},
        "CSV and log files (*.csv *.log *.CSV *.LOG)");
    if (!path.isEmpty()) openFile(path);
}

void MainWindow::openFile(const QString &path) {
    if (!ui_.open->isEnabled()) return;
    if (!supported(path)) {
        ui_.setStatus("Choose a .csv or .log file.", true);
        return;
    }
    start(Task(Operation::Load,path));
}

void MainWindow::chooseExport() {
    QFileDialog dialog(this, "Export filtered rows");
    dialog.setAcceptMode(QFileDialog::AcceptSave);
    dialog.setNameFilters({"CSV (*.csv)", "JSON (*.json)"});
    dialog.setDefaultSuffix("csv");
    dialog.selectFile("filtered");
    connect(&dialog, &QFileDialog::filterSelected, &dialog, [&dialog](const QString &type) {
        dialog.setDefaultSuffix(type.contains("json") ? "json" : "csv");
    });
    if (dialog.exec() == QDialog::Accepted && !dialog.selectedFiles().isEmpty())
        exportFile(dialog.selectedFiles().first());
}

void MainWindow::exportFile(const QString &path) {
    if (!ui_.exportRows->isEnabled()) return;
    const auto extension = QFileInfo(path).suffix().toLower();
    if (extension != "csv" && extension != "json") {
        ui_.setStatus("Use a .csv or .json filename.",true);
        return;
    }
    Task task(extension == "csv" ? Operation::ExportCsv : Operation::ExportJson, path);
    task.source = model_.source();
    task.selection = model_.selection();
    start(std::move(task));
}

void MainWindow::dragEnterEvent(QDragEnterEvent *event) {
    if (ui_.open->isEnabled() && !droppedFile(event->mimeData()).isEmpty())
        event->acceptProposedAction();
}

void MainWindow::dropEvent(QDropEvent *event) {
    const auto path = droppedFile(event->mimeData());
    if (ui_.open->isEnabled() && !path.isEmpty()) {
        event->acceptProposedAction();
        openFile(path);
    }
}

void MainWindow::closeEvent(QCloseEvent *event) {
    debounce_.stop();
    if (worker_) {
        closing_ = true;
        cancel();
        event->ignore();
        return;
    }
    event->accept();
}

void MainWindow::start(Task task) {
    if (worker_ || closing_) return;
    obsolete_ = false;
    ui_.setStatus(taskLabel(task.operation));
    ui_.progress->setValue(0);
    auto *job = new Worker(std::move(task),this);
    worker_ = job;
    connect(job, &Worker::progressChanged, ui_.progress, &QProgressBar::setValue,
            Qt::QueuedConnection);
    connect(job, &QThread::finished, this, [this,job] { finish(job); }, Qt::QueuedConnection);
    refreshActions();
    job->start();
}

void MainWindow::cancel() {
    if (!worker_) return;
    debounce_.stop();
    if (worker_->task().operation == Operation::Filter) {
        obsolete_ = false;
        restoreFilter(applied_);
    }
    worker_->cancel();
    ui_.setStatus("Cancelling…");
    refreshActions();
}

void MainWindow::finish(Worker *job) {
    worker_ = nullptr;
    job->deleteLater();
    if (closing_) {
        close();
        return;
    }
    // Only the most recent query may change the model or the export snapshot.
    if (obsolete_) {
        obsolete_ = false;
        if (!debounce_.isActive()) runFilter();
        else refreshActions();
        return;
    }

    const auto &result = job->result();
    const auto &task = job->task();
    const bool exporting = task.operation == Operation::ExportCsv || task.operation == Operation::ExportJson;
    if (result.cancelled || (job->cancellationRequested() && !exporting)) {
        ui_.setStatus("Cancelled");
    } else if (!result.error.isEmpty()) {
        if (task.operation == Operation::Filter) invalid_ = true;
        ui_.setStatus(result.error, true);
    } else if (exporting) {
        const auto path = QDir::toNativeSeparators(task.path);
        const int count = task.selection.count(*task.source);
        const QLocale numbers(QLocale::English, QLocale::UnitedStates);
        ui_.setStatus(QStringLiteral("Exported %1 rows to %2").arg(numbers.toString(count), path));
    } else if (task.operation == Operation::Filter) {
        applied_ = task.filter;
        model_.selectRows(result.selection);
        ui_.updateResults(model_);
        ui_.setStatus(QStringLiteral("Filtered in %1 ms").arg(result.elapsedMs));
    } else {
        acceptData(result, task.operation == Operation::Sample ? QStringLiteral("sample_100k.log") : task.path);
    }
    refreshActions();
}

void MainWindow::acceptData(const Result &result, const QString &name) {
    Data previous = model_.source();
    model_.replace(result.data);
    if (previous && previous->rowCount() >= 10000) {
        // Releasing hundreds of thousands of strings can stall the event loop.
        QThreadPool::globalInstance()->start([old = std::move(previous)]() mutable { old.reset(); });
    }
    ui_.configureColumns(model_);
    ui_.filename->setText(QFileInfo(name).fileName());
    ui_.filename->setToolTip(QStringLiteral("<qt>%1</qt>").arg(name.toHtmlEscaped()));
    ui_.duration->setText(QStringLiteral("%1 ms").arg(result.elapsedMs));
    {
        const QSignalBlocker block(ui_.scope);
        ui_.scope->clear();
        const bool levels = !result.data->levels.isEmpty();
        ui_.scope->addItem(levels ? "All levels" : "All columns");
        ui_.scope->addItems(levels ? result.data->levels : result.data->headers);
    }
    applied_ = {};
    restoreFilter(applied_);
    ui_.updateResults(model_);
    ui_.setStatus("Ready");
}

void MainWindow::refreshActions() {
    const bool busy = worker_ != nullptr;
    const bool filtering = busy && worker_->task().operation == Operation::Filter;
    const bool idle = !busy && !debounce_.isActive();
    const bool editable = model_.source() && (!busy || (filtering && (obsolete_ || !worker_->cancellationRequested())));
    ui_.open->setEnabled(idle);
    ui_.sample->setEnabled(idle);
    ui_.exportRows->setEnabled(idle && !invalid_ && model_.rowCount() > 0);
    ui_.query->setEnabled(editable);
    ui_.regex->setEnabled(editable);
    ui_.scope->setEnabled(editable);
    ui_.clear->setEnabled(editable && (!ui_.query->text().isEmpty() || ui_.regex->isChecked()
                                      || ui_.scope->currentIndex() > 0));
    ui_.cancel->setEnabled(busy && !worker_->cancellationRequested());
    ui_.cancel->setVisible(busy);
    ui_.progress->setVisible(busy);
    ui_.rowInfo->setVisible(!busy);
}

void MainWindow::editFilter() {
    invalid_ = false;
    if (worker_) {
        obsolete_ = true;
        worker_->cancel();
    }
    debounce_.start();
    refreshActions();
    if (ui_.query->text().isEmpty() && ui_.scope->currentIndex() == 0) {
        debounce_.stop();
        runFilter();
    }
}

void MainWindow::runFilter() {
    // The superseded worker may still be stopping. Its finished handler retries.
    if (worker_ || closing_) return;
    Task task(Operation::Filter);
    task.source = model_.source();
    task.filter.text = ui_.query->text();
    task.filter.regex = ui_.regex->isChecked();
    if (task.source->levels.isEmpty()) task.filter.column = ui_.scope->currentIndex() - 1;
    else if (ui_.scope->currentIndex() > 0) task.filter.level = ui_.scope->currentText();
    if (task.filter.empty()) {
        applied_ = task.filter;
        model_.selectRows({});
        ui_.updateResults(model_);
        ui_.setStatus("Ready");
        refreshActions();
    } else {
        start(std::move(task));
    }
}

void MainWindow::restoreFilter(const Filter &filter) {
    const QSignalBlocker query(ui_.query), regex(ui_.regex), scope(ui_.scope);
    ui_.query->setText(filter.text);
    ui_.regex->setChecked(filter.regex);
    const int index = filter.level.isEmpty() ? filter.column + 1 : ui_.scope->findText(filter.level);
    ui_.scope->setCurrentIndex(index >= 0 && index < ui_.scope->count() ? index : 0);
    invalid_ = false;
}

} // namespace inspector
