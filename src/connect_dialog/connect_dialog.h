#ifndef CONNECT_DIALOG_H
#define CONNECT_DIALOG_H

#include <QDialog>
#include <QSettings>
#include <QSqlDatabase>

namespace Ui { class ConnectDialog; }

class ConnectDialog : public QDialog {
    Q_OBJECT

public:
    explicit ConnectDialog(QWidget *parent = nullptr);
    ~ConnectDialog() override;
    bool tryConnect();

    QString databaseName() const;
    QString host() const;
    int port() const;
    QString username() const;
    QString password() const;


private slots:
    void onConnect();

private:
    void getSettings();
    void saveSettings();
    void initConnections() const;

    Ui::ConnectDialog *ui;
    QSettings *settings;
    QSqlDatabase db;
    QString testConnName;
};

#endif // CONNECT_DIALOG_H