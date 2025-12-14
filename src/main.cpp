#include <QLoggingCategory>
#include <QApplication>
#include <QSqlDatabase>
#include <QDebug>

#include "connect_dialog.h"

int main(int argc, char *argv[]) {
#ifdef QT_DEBUG
    QLoggingCategory::defaultCategory()->setEnabled(QtDebugMsg, true);
#endif

    QApplication app(argc, argv);

    QString connName = "main_connection";

    QSqlDatabase db = QSqlDatabase::addDatabase("QPSQL", connName);
    db.setDatabaseName("postgres");

    ConnectDialog connectDialog(connName);

    if (connectDialog.exec() == QDialog::Accepted) {
        QSqlDatabase db = QSqlDatabase::database(connName);
        qDebug() << "Соединение открыто:" << db.isOpen();
    }

    return 0;
}