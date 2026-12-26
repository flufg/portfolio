#pragma once

#include "tasks.h"

namespace inspector {
void readFile(const QString &path, const Progress &progress, Result &result);
void generateSample(const Progress &progress, Result &result);
} // namespace inspector
