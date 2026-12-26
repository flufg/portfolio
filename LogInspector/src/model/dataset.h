#pragma once

#include <QStringList>
#include <QVector>
#include <memory>
#include <utility>

namespace inspector {

struct Dataset {
    QStringList headers;
    QStringList levels;
    QVector<QStringList> rows;
    int levelColumn = -1;
    int timestampColumn = -1;
    int moduleColumn = -1;
    int messageColumn = -1;

    int rowCount() const { return static_cast<int>(rows.size()); }
    int columnCount() const { return static_cast<int>(headers.size()); }
};

// The worker builds a dataset privately. The GUI and future jobs only read it.
using Data = std::shared_ptr<const Dataset>;

struct Selection {
    bool all = true;
    QVector<int> rows;

    int count(const Dataset &data) const {
        return all ? data.rowCount() : static_cast<int>(rows.size());
    }
    int sourceRow(int row) const { return all ? row : rows.at(row); }
};

struct Filter {
    QString text;
    QString level;
    bool regex = false;
    int column = -1;

    bool empty() const { return text.isEmpty() && level.isEmpty(); }
};

} // namespace inspector
