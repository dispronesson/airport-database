#include <QLoggingCategory>
#include <QApplication>

#include "main_window.h"

int main(int argc, char *argv[]) {
#ifdef QT_DEBUG
    QLoggingCategory::defaultCategory()->setEnabled(QtDebugMsg, true);
#endif

    QApplication app(argc, argv);
    QString connName = "main_connection";
    MainWindow mainWindow(connName);

    return app.exec();
}