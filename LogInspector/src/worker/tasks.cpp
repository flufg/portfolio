#include "tasks.h"
#include "reader.h"

#include <QElapsedTimer>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QSaveFile>
#include <algorithm>

namespace inspector {
namespace {

void filterRows(const Task &task, const Progress &progress, Result &out) {
    const auto &filter = task.filter;
    if (filter.empty()) return;
    const auto &data = *task.source;
    QRegularExpression regex;
    if (filter.regex && !filter.text.isEmpty()) {
        regex = QRegularExpression(filter.text, QRegularExpression::CaseInsensitiveOption);
        if (!regex.isValid()) {
            out.error = QStringLiteral("Invalid regex at %1: %2")
                .arg(regex.patternErrorOffset()).arg(regex.errorString());
            return;
        }
        regex.optimize();
    }
    auto matches = [&](const QString &field) {
        return filter.regex ? regex.match(field).hasMatch()
                            : field.contains(filter.text, Qt::CaseInsensitive);
    };

    out.selection.all = false;
    out.selection.rows.reserve(data.rowCount());
    for (int i = 0; i < data.rowCount(); ++i) {
        if ((filter.regex || i % 256 == 0) && !progress(99LL * i / data.rowCount())) {
            out.cancelled = true;
            return;
        }
        const auto &row = data.rows.at(i);
        if (!filter.level.isEmpty() &&
            row.value(data.levelColumn).trimmed().compare(filter.level, Qt::CaseInsensitive) != 0)
            continue;
        if (filter.text.isEmpty() ||
            (filter.column >= 0 ? matches(row.value(filter.column))
                                : std::any_of(row.cbegin(), row.cend(), matches)))
            out.selection.rows.append(i);
    }
}

void appendCsv(QByteArray &buffer, const QStringList &fields, int columns) {
    for (int i = 0; i < columns; ++i) {
        if (i) buffer += ',';
        QByteArray value = fields.value(i).toUtf8();
        if ((columns == 1 && value.isEmpty()) || value.contains(',') ||
            value.contains('"') || value.contains('\n') || value.contains('\r')) {
            buffer += '"';
            buffer += value.replace("\"", "\"\"");
            buffer += '"';
        } else {
            buffer += value;
        }
    }
    buffer += "\r\n";
}

void exportRows(const Task &task, const Progress &progress, Result &out) {
    QSaveFile file(task.path);
    if (!file.open(QIODevice::WriteOnly)) {
        out.error = file.errorString();
        return;
    }
    const auto &source = *task.source;
    const bool json = task.operation == Operation::ExportJson;
    QByteArray buffer;
    buffer.reserve(128 * 1024);
    auto flush = [&] {
        if (file.write(buffer) != buffer.size()) {
            out.error = file.errorString();
            return false;
        }
        buffer.clear();
        return true;
    };

    if (json) buffer += "[\n";
    else appendCsv(buffer, source.headers, source.columnCount());
    const int count = task.selection.count(source);
    for (int i = 0; i < count; ++i) {
        if (i % 256 == 0 && !progress(99LL * i / count)) {
            out.cancelled = true;
            return; // QSaveFile discards its temporary file.
        }
        const auto &fields = source.rows.at(task.selection.sourceRow(i));
        if (json) {
            if (i) buffer += ",\n";
            QJsonObject object;
            for (int j = 0; j < source.columnCount(); ++j)
                object.insert(source.headers.at(j), fields.value(j));
            buffer += QJsonDocument(object).toJson(QJsonDocument::Compact);
        } else {
            appendCsv(buffer, fields, source.columnCount());
        }
        if (buffer.size() >= 64 * 1024 && !flush()) return;
    }
    if (json) buffer += "\n]\n";
    if (!flush()) return;
    if (!progress(99)) {
        out.cancelled = true;
        return;
    }
    if (!file.commit()) out.error = file.errorString();
}

} // namespace

Result execute(const Task &task, const Progress &progress) {
    Result result;
    QElapsedTimer timer;
    timer.start();
    if (!progress(0)) {
        result.cancelled = true;
        return result;
    }
    switch (task.operation) {
    case Operation::Sample: generateSample(progress, result); break;
    case Operation::Load: readFile(task.path, progress, result); break;
    case Operation::Filter: filterRows(task, progress, result); break;
    case Operation::ExportCsv:
    case Operation::ExportJson: exportRows(task, progress, result); break;
    }
    result.elapsedMs = timer.elapsed();
    if (result.error.isEmpty() && !result.cancelled) progress(100);
    return result;
}

} // namespace inspector
