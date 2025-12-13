#include <QIntValidator>
#include <QMessageBox>

#include "connect_dialog.h"
#include "ui_connect_dialog.h"

ConnectDialog::ConnectDialog(const QString &connectionName, QWidget *parent) : QDialog(parent), ui(new Ui::ConnectDialog) {
    ui->setupUi(this);

    setFixedSize(size());

    settings = new QSettings("example", "database", this);
    db = QSqlDatabase::database(connectionName);

    initConnections();
    getSettings();

    QIntValidator *validator = new QIntValidator(1, 65535, ui->lineEditPort);
    ui->lineEditPort->setValidator(validator);
}

ConnectDialog::~ConnectDialog() {
    delete ui;
}

void ConnectDialog::getSettings() {
    ui->lineEditDbName->setText(settings->value("db/database").toString());
    ui->lineEditHost->setText(settings->value("db/host", "localhost").toString());
    ui->lineEditPort->setText(settings->value("db/port", 5432).toString());
    ui->lineEditUsername->setText(settings->value("db/username").toString());
    ui->lineEditPassword->setText(settings->value("db/password").toString());
    ui->checkBoxRemember->setChecked(settings->value("db/remember").toBool());
}

void ConnectDialog::saveSettings() {
    settings->setValue("db/database", ui->lineEditDbName->text());
    settings->setValue("db/host", ui->lineEditHost->text());
    settings->setValue("db/port", ui->lineEditPort->text().toInt());
    settings->setValue("db/username", ui->lineEditUsername->text());
    settings->setValue("db/password", ui->lineEditPassword->text());
    settings->setValue("db/remember", ui->checkBoxRemember->isChecked());
}

void ConnectDialog::initConnections() const {
    QLineEdit *lineEdits[5] = {
        ui->lineEditDbName, ui->lineEditHost, ui->lineEditPort,
        ui->lineEditUsername, ui->lineEditPassword
    };

    QPushButton *pushButtonConnect = ui->pushButtonConnect;

    auto checkAllFilled = [lineEdits, pushButtonConnect]() {
        for (QLineEdit *edit : lineEdits) {
            if (edit->text().isEmpty()) {
                pushButtonConnect->setEnabled(false);
                return;
            }
        }
        pushButtonConnect->setEnabled(true);
    };

    for (QLineEdit *edit : lineEdits) {
        connect(edit, &QLineEdit::textChanged, checkAllFilled);
    }

    connect(ui->pushButtonEye, &QPushButton::toggled, this, [this](bool checked){
        ui->lineEditPassword->setEchoMode(checked ? QLineEdit::Normal : QLineEdit::Password);
    });

    connect(ui->pushButtonConnect, &QPushButton::clicked, this, &ConnectDialog::onConnect);
}

void ConnectDialog::onConnect() {
    if (tryConnect()) {
        saveSettings();
        if (!ui->checkBoxRemember->isChecked()) settings->remove("db/password");
        accept();
    } else {
        QMessageBox::critical(this, "Ошибка соединения", "Проверьте корректность введенных полей");
    }
}

bool ConnectDialog::tryConnect() {
    db.setDatabaseName(ui->lineEditDbName->text());
    db.setHostName(ui->lineEditHost->text());
    db.setPort(ui->lineEditPort->text().toInt());
    db.setUserName(ui->lineEditUsername->text());
    db.setPassword(ui->lineEditPassword->text());

    return db.open();
}