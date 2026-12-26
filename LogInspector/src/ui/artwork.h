#pragma once

#include <QIcon>
#include <QColor>

namespace inspector::art {

enum class Symbol { Logo, Folder, Sample, Export, Rows, Matches, Clock, Search, Reset, Arrow, File, Drop };

QIcon icon(Symbol symbol, QColor color = QColor("#c6d1e2"));
QPixmap pixmap(Symbol symbol, int size, QColor color = QColor("#c6d1e2"));
void applyTheme();

} // namespace inspector::art
