#include "reader.h"

#include <QDateTime>
#include <QFile>
#include <QFileInfo>
#include <QRandomGenerator>
#include <QRegularExpression>
#include <QSet>
#include <algorithm>
#include <iterator>

namespace inspector {
namespace {

void logHeaders(Dataset &data) {
    data.headers = {"Timestamp", "Level", "Module", "Message"};
    data.timestampColumn = 0;
    data.levelColumn = 1;
    data.moduleColumn = 2;
    data.messageColumn = 3;
}

void inferHeaders(Dataset &data) {
    QSet<QString> seen;
    for (int i = 0; i < data.columnCount(); ++i) {
        auto &name = data.headers[i];
        if (name.trimmed().isEmpty()) name = QStringLiteral("Column %1").arg(i + 1);
        const QString base = name;
        for (int n = 2; seen.contains(name); ++n)
            name = base + QStringLiteral(" (%1)").arg(n);
        seen.insert(name);
        const auto key = name.trimmed().toLower();
        if (key == "level" || key == "severity" || key == "log_level") data.levelColumn = i;
        if (key == "timestamp" || key == "time" || key == "datetime") data.timestampColumn = i;
        if (key == "module" || key == "source" || key == "component") data.moduleColumn = i;
        if (key == "message" || key == "msg") data.messageColumn = i;
    }
}

// A quoted field and an escaped quote may span successive input blocks.
class CsvReader {
public:
    explicit CsvReader(Dataset &data) : data_(data) {}

    bool feed(const QByteArray &bytes) {
        for (char ch : bytes) {
            if (state_ == Quoted) {
                if (ch == '"') state_ = AfterQuote;
                else field_ += ch;
            } else if (ch == ',') {
                endField();
            } else if (ch == '\r' || ch == '\n') {
                endRecord();
            } else if (ch == '"' && state_ == Start) {
                state_ = Quoted;
            } else if (state_ == AfterQuote) {
                if (ch == '"') {
                    field_ += '"';
                    state_ = Quoted;
                } else if (ch != ' ' && ch != '\t') {
                    return false;
                }
            } else {
                state_ = Plain;
                field_ += ch;
            }
        }
        return true;
    }

    bool finish() {
        if (state_ == Quoted) return false;
        endRecord();
        inferHeaders(data_);
        return true;
    }

private:
    void endField() {
        row_.append(QString::fromUtf8(field_));
        field_.resize(0);
        state_ = Start;
    }
    void endRecord() {
        if (row_.isEmpty() && state_ == Start) return;
        endField();
        if (data_.headers.isEmpty()) {
            data_.headers = std::move(row_);
        } else {
            if (row_.size() > data_.columnCount()) data_.headers.resize(row_.size());
            data_.rows.append(std::move(row_));
        }
        row_ = {};
        row_.reserve(data_.columnCount());
    }

    Dataset &data_;
    enum { Start, Plain, Quoted, AfterQuote } state_ = Start;
    QByteArray field_;
    QStringList row_;
};

bool readCsv(QFile &file, Dataset &data, const Progress &progress, Result &out) {
    CsvReader reader(data);
    const qint64 size = std::max<qint64>(1, file.size());
    while (!file.atEnd()) {
        const auto bytes = file.read(128 * 1024);
        if (bytes.isEmpty()) {
            out.error = file.errorString();
            return false;
        }
        if (!reader.feed(bytes)) {
            out.error = QStringLiteral("Invalid CSV after a closing quote in record %1.")
                            .arg(data.rowCount() + (data.headers.isEmpty() ? 1 : 2));
            return false;
        }
        if (!progress(std::min<qint64>(96, 96 * file.pos() / size))) {
            out.cancelled = true;
            return false;
        }
    }
    if (!reader.finish()) {
        out.error = QStringLiteral("Unclosed quoted field at the end of the CSV.");
        return false;
    }
    return true;
}

bool readLog(QFile &file, Dataset &data, const Progress &progress, Result &out) {
    logHeaders(data);
    const QRegularExpression pattern(QStringLiteral(
        R"(^\s*(?:\[?(\d{4}[-/]\d\d[-/]\d\d[ T]\d\d:\d\d:\d\d(?:[.,]\d+)?(?:Z|[+-]\d\d:?\d\d)?)\]?\s+)?\s*)"
        R"(\[?(TRACE|DEBUG|INFO|WARN(?:ING)?|ERR(?:OR)?|FATAL|CRITICAL)\]?(?=\s|:|$)\s*:?\s*)"
        R"((?:\[([^\]]+)\]\s*|([\w./-]+)\s*(?::| - )\s*)?(.*)$)"),
        QRegularExpression::CaseInsensitiveOption);
    pattern.optimize();
    const qint64 size = std::max<qint64>(1, file.size());
    while (!file.atEnd()) {
        auto bytes = file.readLine();
        if (bytes.isEmpty()) {
            out.error = file.errorString();
            return false;
        }
        if (bytes.endsWith('\n')) bytes.chop(1);
        if (bytes.endsWith('\r')) bytes.chop(1);
        const auto line = QString::fromUtf8(bytes);
        const auto match = pattern.match(line);
        if (match.hasMatch()) {
            data.rows.append(QStringList{match.captured(1), match.captured(2),
                match.capturedStart(3) >= 0 ? match.captured(3) : match.captured(4),
                match.captured(5)});
        } else {
            data.rows.append(QStringList{{}, {}, {}, line});
        }
        if (data.rowCount() % 256 == 0 && !progress(std::min<qint64>(96, 96 * file.pos() / size))) {
            out.cancelled = true;
            return false;
        }
    }
    return true;
}

} // namespace

void readFile(const QString &path, const Progress &progress, Result &out) {
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        out.error = file.errorString();
        return;
    }
    if (file.peek(3) == "\xef\xbb\xbf") file.seek(3);
    auto data = std::make_shared<Dataset>();
    data->rows.reserve(std::min<qint64>(file.size() / 80, 500000));
    const bool log = QFileInfo(path).suffix().compare("log", Qt::CaseInsensitive) == 0;
    const auto header = file.peek(128).simplified().toLower().replace("\"", "").replace(" ", "");
    const bool csvHeader = header.startsWith("timestamp,level,") ||
                           header.startsWith("timestamp,severity,");
    // A .log file may also contain four CSV fields with no header. Require
    // a date and a known level before interpreting commas as separators.
    const bool bareCsv = log && !csvHeader && QRegularExpression(QStringLiteral(
        R"(^\d{4}[-/]\d\d[-/]\d\d[^,\r\n]*,(?:trace|debug|info|warn(?:ing)?|err(?:or)?|fatal|critical),)"))
        .match(QString::fromUtf8(header)).hasMatch();
    const bool csvLog = log && (csvHeader || bareCsv);
    if (bareCsv) logHeaders(*data);
    if (log && !csvLog) {
        if (!readLog(file, *data, progress, out)) return;
    } else if (!readCsv(file, *data, progress, out)) {
        return;
    }
    if (file.error() != QFileDevice::NoError) {
        out.error = file.errorString();
        return;
    }
    if (data->headers.isEmpty()) {
        out.error = QStringLiteral("No CSV header found.");
        return;
    }
    if (data->levelColumn >= 0) {
        QSet<QString> levels;
        for (int i = 0; i < data->rowCount(); ++i) {
            if (i % 1024 == 0 && !progress(96 + 3LL * i / data->rowCount())) {
                out.cancelled = true;
                return;
            }
            const QString level = data->rows.at(i).value(data->levelColumn).trimmed().toUpper();
            if (!level.isEmpty()) levels.insert(level);
            // Avoid building an enormous combo box for high-cardinality CSV columns.
            if (levels.size() > 100) {
                data->levelColumn = -1;
                levels.clear();
                break;
            }
        }
        data->levels = levels.values();
        data->levels.sort();
    }
    out.data = std::move(data);
}

void generateSample(const Progress &progress, Result &out) {
    struct Record { QString level, module, message; };
    const Record examples[] = {
        {"INFO", "Gateway", "GET /api/v2/orders/%1 returned 200 in %2 ms"},
        {"INFO", "Auth", "Session renewed for user %1"},
        {"WARN", "Cache", "Cache miss for product:%1, fetching from storage"},
        {"DEBUG", "Scheduler", "Queued background job #%1 on worker %2"},
        {"INFO", "Database", "Connection acquired from pool in %2 ms"},
        {"ERROR", "Payments", "Payment request %1 failed: upstream timeout"},
        {"INFO", "Storage", "Uploaded invoice_%1.pdf in %2 ms"},
        {"WARN", "Gateway", "Rate limit approaching for client %1"},
        {"INFO", "Orders", "Order #%1 confirmed and sent to fulfillment"},
        {"DEBUG", "Cache", "Refreshed session:%1 with a 30 minute TTL"},
        {"INFO", "Worker", "Processed %2 events from the notification queue"},
        {"ERROR", "Database", "Query timeout while reading order #%1"},
        {"INFO", "Search", "Index updated with %2 new documents"},
        {"WARN", "Storage", "Slow write detected on volume data-01 for file %1"},
        {"INFO", "Auth", "User %1 signed in successfully"},
        {"INFO", "Gateway", "POST /api/v2/checkout returned 201 in %2 ms"},
        {"DEBUG", "Payments", "Validated billing details for account %1"},
        {"INFO", "Scheduler", "Completed batch %1 in %2 ms"},
        {"ERROR", "Auth", "Token validation failed for user %1: expired signature"},
        {"INFO", "Worker", "Dispatched email notification for order #%1"}
    };
    constexpr int count = 100000;
    auto data = std::make_shared<Dataset>();
    logHeaders(*data);
    data->levels = {"ERROR", "WARN", "INFO", "DEBUG"};
    data->rows.reserve(count);
    QRandomGenerator random(42);
    const auto start = QDateTime::currentDateTimeUtc().addSecs(-7200);
    for (int i = 0; i < count; ++i) {
        if (i % 256 == 0 && !progress(99 * i / count)) {
            out.cancelled = true;
            return;
        }
        const auto &entry = examples[i < 10 ? i : random.bounded(int(std::size(examples)))];
        QString message = entry.message;
        message.replace("%1", QString::number(random.bounded(10000, 99999)));
        message.replace("%2", QString::number(random.bounded(2, 97)));
        data->rows.append(QStringList{start.addMSecs(72LL * i).toString("yyyy-MM-dd HH:mm:ss.zzz"),
                                      entry.level, entry.module, std::move(message)});
    }
    out.data = std::move(data);
}

} // namespace inspector
