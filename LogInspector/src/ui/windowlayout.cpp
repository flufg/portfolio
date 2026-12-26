#include "windowlayout.h"
#include "artwork.h"
#include "rowdelegate.h"
#include "model/tablemodel.h"

#include <QComboBox>
#include <QFrame>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QListView>
#include <QLocale>
#include <QPainter>
#include <QProgressBar>
#include <QPushButton>
#include <QStackedWidget>
#include <QTableView>
#include <QVBoxLayout>

namespace inspector {
namespace {

using art::Symbol;

class ScopeBox final : public QComboBox {
public:
    using QComboBox::QComboBox;
protected:
    void paintEvent(QPaintEvent *event) override {
        QComboBox::paintEvent(event);
        QPainter painter(this);
        static const auto arrow = art::icon(Symbol::Arrow);
        arrow.paint(&painter, width() - 28, (height() - 16) / 2, 16, 16);
    }
};

QLabel *label(const QString &name, const QString &text = {}) {
    auto *result = new QLabel(text);
    result->setObjectName(name);
    result->setTextFormat(Qt::PlainText);
    return result;
}

QPushButton *button(const QString &name, const QString &text, Symbol symbol,
                    QColor color = QColor("#dce6f8")) {
    auto *result = new QPushButton(art::icon(symbol, color), text);
    result->setObjectName(name);
    result->setCursor(Qt::PointingHandCursor);
    result->setIconSize({18,18});
    result->setFixedHeight(39);
    return result;
}

QLabel *card(QHBoxLayout *container, const QString &id, const QString &title,
             Symbol symbol, QColor ink, QColor background) {
    auto *frame = new QFrame;
    frame->setObjectName("card");
    frame->setFixedHeight(96);
    auto *layout = new QHBoxLayout(frame);
    layout->setContentsMargins(20,12,20,12);
    auto *details = new QVBoxLayout;
    details->setSpacing(2);
    details->addWidget(label("metricTitle", title));
    auto *value = label(id, "0");
    value->setProperty("metric", true);
    details->addWidget(value);
    layout->addLayout(details, 1);
    auto *image = label("metricIcon");
    image->setStyleSheet(QStringLiteral("background-color: %1; border-radius: 12px;").arg(background.name()));
    image->setFixedSize(44,44);
    image->setAlignment(Qt::AlignCenter);
    image->setPixmap(art::pixmap(symbol, 24, ink));
    layout->addWidget(image);
    container->addWidget(frame, 1);
    return value;
}

} // namespace

void WindowLayout::setup(QWidget *root, TableModel *model) {
    auto *layout = new QVBoxLayout(root);
    layout->setContentsMargins(26,22,26,20);
    layout->setSpacing(18);
    auto *top = new QHBoxLayout;
    top->setSpacing(11);
    auto *logo = label("logo");
    logo->setPixmap(art::pixmap(Symbol::Logo, 40));
    top->addWidget(logo);
    top->addWidget(label("title", "Log Inspector"));
    top->addSpacing(8);
    filename = label("filename");
    filename->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    top->addWidget(filename, 1);
    sample = button("sampleButton", "Generate 100k Sample Rows", Symbol::Sample);
    open = button("openButton", "Open File", Symbol::Folder, Qt::white);
    top->addWidget(sample);
    top->addWidget(open);
    layout->addLayout(top);

    auto *cards = new QHBoxLayout;
    cards->setSpacing(15);
    total = card(cards,"totalRows","Total Rows",Symbol::Rows,QColor("#80aeff"),QColor("#1e3254"));
    matches = card(cards,"filteredMatches","Filtered Matches",Symbol::Matches,QColor("#52dbbf"),QColor("#163934"));
    duration = card(cards,"parseTime","Parse Time",Symbol::Clock,QColor("#b69afa"),QColor("#31284a"));
    duration->setText("0 ms");
    layout->addLayout(cards);

    auto *panel = new QFrame;
    panel->setObjectName("panel");
    layout->addWidget(panel,1);
    auto *body = new QVBoxLayout(panel);
    body->setContentsMargins(1,1,1,1);
    body->setSpacing(0);
    auto *toolbar = new QHBoxLayout;
    toolbar->setContentsMargins(16,15,16,15);
    toolbar->setSpacing(10);
    query = new QLineEdit;
    query->setObjectName("query");
    query->setPlaceholderText("Search keywords or regex");
    query->setAccessibleName("Search");
    query->setMinimumWidth(214);
    query->setFixedHeight(39);
    query->setTextMargins(32,0,42,0);
    auto *search = new QLabel(query);
    search->setPixmap(art::pixmap(Symbol::Search, 18, QColor("#8fa0bb")));
    search->setAttribute(Qt::WA_TransparentForMouseEvents);
    regex = new QPushButton(".*",query);
    regex->setObjectName("regexButton");
    regex->setFixedSize(31,27);
    regex->setCheckable(true);
    regex->setCursor(Qt::PointingHandCursor);
    regex->setAccessibleName("Regular expression");
    regex->setToolTip("Use a regular expression (case-insensitive)");
    auto *inset = new QHBoxLayout(query);
    inset->setContentsMargins(12,0,6,0);
    inset->addWidget(search);
    inset->addStretch();
    inset->addWidget(regex);
    toolbar->addWidget(query,1);

    scope = new ScopeBox;
    scope->setObjectName("scope");
    scope->setAccessibleName("Severity or column");
    scope->setView(new QListView);
    scope->setFixedSize(158,39);
    scope->setCursor(Qt::PointingHandCursor);
    scope->addItem("All levels");
    toolbar->addWidget(scope);
    clear = button("clearButton", "Clear", Symbol::Reset, QColor("#9cacc6"));
    toolbar->addWidget(clear);
    toolbar->addSpacing(12);
    exportRows = button("exportButton", "Export Filtered", Symbol::Export, QColor("#91b8ff"));
    toolbar->addWidget(exportRows);
    body->addLayout(toolbar);

    pages = new QStackedWidget;
    pages->setObjectName("pages");
    body->addWidget(pages,1);
    auto *placeholder = new QFrame;
    placeholder->setObjectName("placeholder");
    auto *empty = new QVBoxLayout(placeholder);
    empty->setSpacing(10);
    empty->addStretch();
    emptyIcon = label("emptyIcon");
    emptyTitle = label("emptyTitle");
    emptyCaption = label("emptyCaption");
    for (auto *item : {emptyIcon,emptyTitle,emptyCaption}) {
        item->setAlignment(Qt::AlignCenter);
        empty->addWidget(item);
    }
    empty->addStretch();
    pages->addWidget(placeholder);

    table = new QTableView;
    table->setObjectName("table");
    table->setModel(model);
    table->setItemDelegate(new RowDelegate(table));
    table->setShowGrid(false);
    table->setWordWrap(false);
    table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    table->setSelectionBehavior(QAbstractItemView::SelectRows);
    table->setSelectionMode(QAbstractItemView::SingleSelection);
    table->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    table->setHorizontalScrollMode(QAbstractItemView::ScrollPerPixel);
    table->setMouseTracking(true);
    table->verticalHeader()->hide();
    table->verticalHeader()->setSectionResizeMode(QHeaderView::Fixed);
    table->verticalHeader()->setDefaultSectionSize(35);
    auto *header = table->horizontalHeader();
    header->setSectionsClickable(false);
    header->setDefaultAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    header->setDefaultSectionSize(166);
    header->setMinimumSectionSize(60);
    header->setStretchLastSection(true);
    pages->addWidget(table);

    auto *footer = new QFrame;
    footer->setObjectName("footer");
    footer->setFixedHeight(48);
    auto *bar = new QHBoxLayout(footer);
    bar->setContentsMargins(17,6,16,6);
    bar->setSpacing(10);
    status = label("status");
    status->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Preferred);
    bar->addWidget(status,1);
    rowInfo = label("rowInfo");
    bar->addWidget(rowInfo);
    progress = new QProgressBar;
    progress->setObjectName("progress");
    progress->setFixedSize(210,19);
    progress->setRange(0,100);
    progress->setAlignment(Qt::AlignCenter);
    bar->addWidget(progress);
    cancel = button("cancelButton","Cancel",Symbol::Reset);
    cancel->setFixedHeight(31);
    bar->addWidget(cancel);
    body->addWidget(footer);
    updateResults(*model);
    setStatus("Ready");
}

void WindowLayout::configureColumns(const TableModel &model) {
    for (int col = 0; col < model.columnCount(); ++col) {
        int width = 166;
        switch (model.kind(col)) {
        case TableModel::Number: width = 84; break;
        case TableModel::Timestamp: width = 223; break;
        case TableModel::Level: width = 115; break;
        case TableModel::Module: width = 152; break;
        case TableModel::Message: width = 320; break;
        case TableModel::General: break;
        }
        table->setColumnWidth(col, width);
    }
    table->scrollToTop();
}

void WindowLayout::updateResults(const TableModel &model) {
    const QLocale numbers(QLocale::English, QLocale::UnitedStates);
    const int count = model.source() ? model.source()->rowCount() : 0;
    total->setText(numbers.toString(count));
    matches->setText(numbers.toString(model.rowCount()));
    rowInfo->setText(model.source() ? QStringLiteral("%1 of %2 rows").arg(matches->text(),total->text())
                                    : QStringLiteral("CSV  /  LOG"));
    if (model.rowCount() == 0) {
        emptyIcon->setPixmap(art::pixmap(count ? Symbol::Search : Symbol::Drop, count ? 44 : 92,
                                         QColor("#78aaff")));
        emptyTitle->setText(count ? "No matching rows" : model.source() ? "No data rows" : "Drop a CSV or LOG file here");
        emptyCaption->setText(count ? "Change your search or clear the filters."
                                    : "Open a file or generate 100,000 sample rows to get started.");
        pages->setCurrentIndex(0);
    } else {
        pages->setCurrentWidget(table);
    }
}

void WindowLayout::setStatus(const QString &message, bool error) {
    status->setStyleSheet(error ? "color: #ff949b;" : "color: #a6b6cd;");
    status->setText(message);
    status->setToolTip(QStringLiteral("<qt>%1</qt>").arg(message.toHtmlEscaped()));
}

} // namespace inspector
