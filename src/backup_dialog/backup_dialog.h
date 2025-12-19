#ifndef BACKUP_DIALOG_H
#define BACKUP_DIALOG_H

#include <QDialog>
#include <QAction>
#include <QSqlDatabase>
#include <QProcess>
#include <QTimer>
#include <QStandardItem>

#include "config.h"

namespace Ui { class BackupDialog; }

class BackupDialog : public QDialog {
    Q_OBJECT

public:
    explicit BackupDialog(QStandardItem *item, const QSqlDatabase &db, QWidget *parent = nullptr);
    ~BackupDialog() override;

protected:
    void closeEvent(QCloseEvent *event) override;

private:
    void initConnections();
    void setupWindowTitle();

    void onBrowseClicked();
    void onIndexChanged(int index);
    void onSaveButton();

    void setRunning(bool running);\
    bool tryClose();

    enum Format {
        Plain,
        Custom
    };

    Ui::BackupDialog *ui;
    QAction *browseAction;
    QTimer *watchdog;

    QSqlDatabase db;
    QProcess proc;

    QString objName;
    QString schemaName;
    TreeNodeType nodeType;

    Format format = Plain;
};

#endif // BACKUP_DIALOG_H