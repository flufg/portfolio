#pragma once

#include <QStyledItemDelegate>

namespace inspector {

class RowDelegate final : public QStyledItemDelegate {
public:
    explicit RowDelegate(QObject *parent);
    void paint(QPainter *painter, const QStyleOptionViewItem &option,
               const QModelIndex &index) const override;

private:
    QFont mono_;
    QFont badge_;
    QFont text_;
};

} // namespace inspector
