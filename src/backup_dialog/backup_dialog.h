#ifndef BACKUP_DIALOG_H
#define backup_dialog

#include <QDialog>
#include <QAction>
#include <QSqlDatabase>
#include <QProcess>

namespace Ui { class BackupDialog; }

class BackupDialog : public QDialog {
    Q_OBJECT

public:
    explicit BackupDialog(const QString &targetName, const QSqlDatabase &db, QWidget *parent = nullptr);
    ~BackupDialog() override;

private:
    void initConnections();

    void onBrowseClicked();
    void onIndexChanged(int index);
    void onSaveButton();

    enum Format {
        Plain,
        Custom
    };

    Ui::BackupDialog *ui;
    QAction *browseAction;
    QSqlDatabase db;
    QProcess proc;

    Format format = Plain;
};

#endif // backup_dialog