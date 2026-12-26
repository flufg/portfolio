#pragma once

#include "tasks.h"
#include <QThread>
#include <atomic>

namespace inspector {

class Worker final : public QThread {
    Q_OBJECT
public:
    explicit Worker(Task task, QObject *parent = nullptr);
    ~Worker() override;
    void cancel() { cancelled_.store(true); }
    bool cancellationRequested() const { return cancelled_.load(); }
    const Task &task() const { return task_; }
    // Read only from the queued finished handler after the worker exits.
    const Result &result() const { return result_; }

signals:
    void progressChanged(int percent);

protected:
    void run() override;

private:
    std::atomic_bool cancelled_{false};
    const Task task_;
    Result result_;
};

} // namespace inspector
