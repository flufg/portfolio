#include "rowdelegate.h"
#include "model/tablemodel.h"

#include <QApplication>
#include <QPainter>

namespace inspector {

RowDelegate::RowDelegate(QObject *parent) : QStyledItemDelegate(parent) {
    mono_.setFamilies({"Cascadia Mono", "Consolas", "DejaVu Sans Mono", "monospace"});
    mono_.setPixelSize(13);
    badge_ = QApplication::font();
    badge_.setWeight(QFont::DemiBold);
    badge_.setPixelSize(11);
    text_ = QApplication::font();
    text_.setPixelSize(14);
}

void RowDelegate::paint(QPainter *p, const QStyleOptionViewItem &option, const QModelIndex &index) const {
    const auto kind = static_cast<const TableModel *>(index.model())->kind(index.column());
    const auto rect = option.rect.adjusted(14, 0, -6, 0);
    if (rect.width() < 2) return;
    auto value = index.data().toString();
    p->save();
    p->setClipRect(option.rect);
    if (option.state & QStyle::State_Selected) p->fillRect(option.rect, QColor("#233e65"));
    else if (option.state & QStyle::State_MouseOver) p->fillRect(option.rect, QColor("#202b3b"));
    else if (index.row() % 2) p->fillRect(option.rect, QColor("#171e29"));

    if (kind == TableModel::Level && !value.trimmed().isEmpty()) {
        value = value.trimmed().toUpper();
        QColor fg("#aabbd2"), bg("#273145");
        if (value == "INFO") { fg = QColor("#69b2ff"); bg = QColor("#193657"); }
        else if (value == "WARN" || value == "WARNING") { fg = QColor("#ffca66"); bg = QColor("#41331e"); }
        else if (value == "ERROR" || value == "ERR" || value == "FATAL" || value == "CRITICAL") {
            fg = QColor("#ff868e"); bg = QColor("#45252e");
        } else if (value == "DEBUG") { fg = QColor("#b9a2ff"); bg = QColor("#30284a"); }
        p->setRenderHint(QPainter::Antialiasing);
        p->setFont(badge_);
        const int width = qMin(rect.width(), qMax(58, p->fontMetrics().horizontalAdvance(value) + 16));
        const QRect pill(rect.left(), rect.top() + (rect.height() - 21) / 2, width, 21);
        p->setPen(Qt::NoPen);
        p->setBrush(bg);
        p->drawRoundedRect(pill, 5, 5);
        p->setPen(fg);
        p->drawText(pill, Qt::AlignCenter, p->fontMetrics().elidedText(value, Qt::ElideRight, width - 4));
    } else {
        p->setFont(kind == TableModel::Number || kind == TableModel::Timestamp ? mono_ : text_);
        p->setPen(kind == TableModel::Number ? QColor("#7e8ea7") :
                  kind == TableModel::Timestamp ? QColor("#a5b5cb") :
                  kind == TableModel::Module ? QColor("#bfcee4") : QColor("#dee6f2"));
        if (value.size() > 4096) value = value.left(4096) + QStringLiteral("…");
        for (QChar ch : {QChar('\r'), QChar('\n'), QChar('\t')}) {
            if (value.contains(ch)) value.replace(ch, QChar(' '));
        }
        const auto elided = p->fontMetrics().elidedText(value, Qt::ElideRight, rect.width());
        p->drawText(rect, Qt::AlignLeft | Qt::AlignVCenter | Qt::TextSingleLine, elided);
    }
    p->restore();
}

} // namespace inspector
