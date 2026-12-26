#include "artwork.h"

#include <QApplication>
#include <QFile>
#include <QPainter>
#include <QPalette>

namespace inspector::art {
namespace {

void draw(QPainter &p, Symbol symbol, QColor color) {
    p.setPen(QPen(color, 1.75, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    auto line = [&](int x1, int y1, int x2, int y2) { p.drawLine(x1, y1, x2, y2); };
    auto path = [&](std::initializer_list<QPoint> points) {
        p.drawPolyline(points.begin(), int(points.size()));
    };
    switch (symbol) {
    case Symbol::Logo: {
        QLinearGradient blue(2, 1, 21, 23);
        blue.setColorAt(0, QColor("#5899ff"));
        blue.setColorAt(1, QColor("#305cf2"));
        p.setPen(Qt::NoPen);
        p.setBrush(blue);
        p.drawRoundedRect(QRectF(0, 0, 24, 24), 6, 6);
        p.setPen(QPen(Qt::white, 1.65, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        line(5, 7, 6, 7); line(9, 7, 18, 7);
        line(5, 12, 6, 12); line(9, 12, 13, 12);
        line(5, 17, 6, 17); line(9, 17, 11, 17);
        p.setBrush(QColor("#396af5"));
        p.drawEllipse(QRectF(14, 12, 5, 5));
        line(19, 17, 21, 19);
        break;
    }
    case Symbol::Folder:
        path({{2,17},{2,5},{3,4},{9,4},{11,7},{19,7},{20,8},{20,10}});
        path({{2,18},{5,10},{22,10},{19,19},{3,19},{2,18}});
        break;
    case Symbol::Sample:
        p.drawRoundedRect(QRectF(3,3,18,18), 4, 4);
        p.setBrush(color);
        for (QPoint pt : {QPoint(8,8), QPoint(16,8), QPoint(12,12), QPoint(8,16), QPoint(16,16)})
            p.drawEllipse(pt, 1, 1);
        break;
    case Symbol::Export:
        line(12, 3, 12, 15);
        path({{7,10},{12,15},{17,10}});
        path({{3,15},{3,19},{4,20},{20,20},{21,19},{21,15}});
        break;
    case Symbol::Rows:
        for (int y : {4,10,16}) p.drawRoundedRect(QRectF(3,y,18,4), 1, 1);
        break;
    case Symbol::Matches:
        path({{3,4},{21,4},{14,12},{14,18},{10,20},{10,12},{3,4}});
        break;
    case Symbol::Clock:
        p.drawEllipse(QRectF(4,5,16,16));
        line(10,2,14,2); line(12,5,12,2); line(18,7,20,5);
        line(12,13,15,10);
        break;
    case Symbol::Search:
        p.drawEllipse(QRectF(3,3,14,14));
        line(15,15,21,21);
        break;
    case Symbol::Reset:
        path({{3,4},{3,10},{9,10}});
        p.drawArc(QRectF(4,4,16,16), 165*16, -300*16);
        break;
    case Symbol::Arrow:
        path({{6,9},{12,15},{18,9}});
        break;
    case Symbol::File:
        path({{5,2},{14,2},{19,7},{19,22},{5,22},{5,2}});
        path({{14,2},{14,7},{19,7}});
        line(8,12,16,12); line(8,16,14,16);
        break;
    case Symbol::Drop: {
        p.setPen(Qt::NoPen);
        p.setBrush(QColor("#192942"));
        p.drawEllipse(QRectF(1,1,22,22));
        p.setPen(QPen(QColor("#80acff"), 0.6, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        p.setBrush(QColor("#264476"));
        p.drawRoundedRect(QRectF(7,5,9,12), 1, 1);
        p.setPen(QPen(QColor("#abc9ff"), 0.55, Qt::SolidLine, Qt::RoundCap));
        line(9,8,14,8); line(9,10,12,10);
        p.setPen(QPen(QColor("#8bb4ff"), 0.6, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        p.setBrush(QColor("#345fa8"));
        p.drawPolygon(QPolygon({{4,12},{9,12},{10,14},{14,14},{15,12},{20,12},{19,18},{5,18}}));
        break;
    }
    }
}

} // namespace

QPixmap pixmap(Symbol symbol, int size, QColor color) {
    QPixmap pix(size * 2, size * 2);
    pix.setDevicePixelRatio(2);
    pix.fill(Qt::transparent);
    QPainter p(&pix);
    p.setRenderHint(QPainter::Antialiasing);
    p.scale(size / 24., size / 24.);
    draw(p, symbol, color);
    return pix;
}

QIcon icon(Symbol symbol, QColor color) {
    const int size = symbol == Symbol::Logo ? 64 : 20;
    QIcon result(pixmap(symbol, size, color));
    result.addPixmap(pixmap(symbol, size, QColor("#647186")), QIcon::Disabled);
    return result;
}

void applyTheme() {
    QApplication::setStyle("Fusion");
    QPalette palette;
    palette.setColor(QPalette::Window, QColor("#0e121a"));
    palette.setColor(QPalette::Base, QColor("#141a24"));
    palette.setColor(QPalette::Text, QColor("#dde6f4"));
    palette.setColor(QPalette::WindowText, QColor("#dde6f4"));
    palette.setColor(QPalette::ButtonText, QColor("#dde6f4"));
    palette.setColor(QPalette::Button, QColor("#1a2230"));
    palette.setColor(QPalette::PlaceholderText, QColor("#8190a7"));
    palette.setColor(QPalette::Highlight, QColor("#326de2"));
    palette.setColor(QPalette::HighlightedText, Qt::white);
    QApplication::setPalette(palette);

    QFont font = QApplication::font();
    font.setFamilies({"Inter", "Segoe UI", "Noto Sans", "DejaVu Sans"});
    font.setPixelSize(14);
    QApplication::setFont(font);
    QApplication::setWindowIcon(icon(Symbol::Logo));
    QFile sheet(":/styles.qss");
    if (sheet.open(QIODevice::ReadOnly)) qApp->setStyleSheet(QString::fromUtf8(sheet.readAll()));
}

} // namespace inspector::art
