#pragma once

#include "model/dataset.h"
#include <functional>

namespace inspector {

enum class Operation { Load, Sample, Filter, ExportCsv, ExportJson };

struct Task {
    explicit Task(Operation op, QString filename = {}) : operation(op), path(std::move(filename)) {}

    Operation operation;
    QString path;
    Data source;
    Filter filter;
    Selection selection;
};

struct Result {
    Data data;
    Selection selection;
    QString error;
    bool cancelled = false;
    qint64 elapsedMs = 0;
};

// Returning false from a checkpoint asks the current operation to stop.
using Progress = std::function<bool(int)>;
Result execute(const Task &task, const Progress &progress);

} // namespace inspector
