#ifndef CONNECT_DIALOG_H
#define CONNECT_DIALOG_H

#include <QDialog>
#include <QSettings>
#include <QSqlDatabase>

namespace Ui { class ConnectDialog; }

class ConnectDialog : public QDialog {
    Q_OBJECT

public:
    explicit ConnectDialog(const QString &connectionName, QWidget *parent = nullptr);
    ~ConnectDialog() override;
    bool tryConnect();

private slots:
    void onConnect();

private:
    void getSettings();
    void saveSettings();
    void initConnections() const;

    Ui::ConnectDialog *ui;
    QSettings *settings;
    QSqlDatabase db;
};

#endif // CONNECT_DIALOG_H