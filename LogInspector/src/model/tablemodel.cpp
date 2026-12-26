#include "tablemodel.h"

namespace inspector {

int TableModel::rowCount(const QModelIndex &parent) const {
    return parent.isValid() || !source_ ? 0 : selection_.count(*source_);
}

int TableModel::columnCount(const QModelIndex &parent) const {
    return parent.isValid() || !source_ ? 0 : 1 + source_->columnCount();
}

QVariant TableModel::data(const QModelIndex &index, int role) const {
    if ((role != Qt::DisplayRole && role != Qt::ToolTipRole) || !index.isValid()
        || index.row() >= rowCount() || index.column() >= columnCount())
        return {};

    const int row = selection_.sourceRow(index.row());
    if (index.column() == 0)
        return QString::number(row + 1);
    const auto &fields = source_->rows.at(row);
    const QString value = fields.value(index.column() - 1);
    if (role == Qt::ToolTipRole) {
        QString preview = value.left(4096).toHtmlEscaped().replace('\n', QStringLiteral("<br>"));
        if (value.size() > 4096) preview += QStringLiteral("…");
        return QStringLiteral("<qt>%1</qt>").arg(preview);
    }
    return value;
}

QVariant TableModel::headerData(int section, Qt::Orientation orientation, int role) const {
    if (role != Qt::DisplayRole || orientation != Qt::Horizontal || !source_ || section < 0)
        return {};
    return section == 0 ? QStringLiteral("#") : source_->headers.value(section - 1).toUpper();
}

Qt::ItemFlags TableModel::flags(const QModelIndex &index) const {
    return index.isValid() ? Qt::ItemIsEnabled | Qt::ItemIsSelectable : Qt::NoItemFlags;
}

TableModel::ColumnKind TableModel::kind(int column) const {
    if (column == 0) return Number;
    if (!source_) return General;
    if (column - 1 == source_->timestampColumn) return Timestamp;
    if (column - 1 == source_->levelColumn) return Level;
    if (column - 1 == source_->moduleColumn) return Module;
    if (column - 1 == source_->messageColumn) return Message;
    return General;
}

void TableModel::replace(Data source) {
    beginResetModel();
    source_ = std::move(source);
    selection_ = {};
    endResetModel();
}

void TableModel::selectRows(Selection selection) {
    beginResetModel();
    selection_ = std::move(selection);
    endResetModel();
}

} // namespace inspector
