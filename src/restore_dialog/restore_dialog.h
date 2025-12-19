#ifndef RESTORE_DIALOG_H
#define RESTORE_DIALOG_H

#include <QDialog>
#include <QAction>
#include <QSqlDatabase>
#include <QProcess>
#include <QTimer>
#include <QStandardItem>

#include "config.h"

namespace Ui { class RestoreDialog; }

class RestoreDialog : public QDialog {
    Q_OBJECT

public:
    explicit RestoreDialog(QStandardItem *item, const QSqlDatabase &db, QWidget *parent = nullptr);
    ~RestoreDialog() override;

protected:
    void closeEvent(QCloseEvent *event) override;

private:
    void initConnections();
    void setupWindowTitle();

    void onBrowseClicked();
    void onIndexChanged(int index);
    void onRestoreButton();

    void setRunning(bool running);
    bool tryClose();

    enum Format {
        Plain,
        Custom
    };

    Ui::RestoreDialog *ui;
    QAction *browseAction;
    QTimer *watchdog;

    QSqlDatabase db;
    QProcess proc;

    QString objName;
    QString schemaName;
    TreeNodeType nodeType;

    Format format = Custom;
};

#endif // RESTORE_DIALOG_H