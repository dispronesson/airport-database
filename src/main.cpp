#include <QLoggingCategory>
#include <QApplication>
#include <QSqlDatabase>
#include <QDebug>

#include "connect_dialog.h"
#include "main_window.h"

int main(int argc, char *argv[]) {
#ifdef QT_DEBUG
    QLoggingCategory::defaultCategory()->setEnabled(QtDebugMsg, true);
#endif

    QApplication app(argc, argv);

    QString connName = "main_connection";
    ConnectDialog connectDialog(connName);

    if (connectDialog.exec() == QDialog::Accepted) {
        MainWindow mainWindow(connName);
        mainWindow.show();
        return app.exec();
    }

    return 0;
}