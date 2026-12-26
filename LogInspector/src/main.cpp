#include "ui/artwork.h"
#include "ui/mainwindow.h"

#include <QApplication>

int main(int argc, char **argv) {
    QApplication app(argc, argv);
    QApplication::setApplicationName("LogInspector");
    QApplication::setApplicationDisplayName("Log Inspector");
    inspector::art::applyTheme();

    inspector::MainWindow window;
    window.show();
    if (app.arguments().size() > 1) window.openFile(app.arguments().at(1));
    return app.exec();
}
