#pragma once

#include "dataset.h"
#include <QAbstractTableModel>

namespace inspector {

class TableModel final : public QAbstractTableModel {
public:
    enum ColumnKind { Number, Timestamp, Level, Module, Message, General };
    explicit TableModel(QObject *parent = nullptr) : QAbstractTableModel(parent) {}
    int rowCount(const QModelIndex &parent = {}) const override;
    int columnCount(const QModelIndex &parent = {}) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QVariant headerData(int section, Qt::Orientation orientation, int role) const override;
    Qt::ItemFlags flags(const QModelIndex &index) const override;

    ColumnKind kind(int column) const;
    void replace(Data source);
    void selectRows(Selection selection);
    const Data &source() const { return source_; }
    const Selection &selection() const { return selection_; }

private:
    Data source_;
    Selection selection_;
};

} // namespace inspector
