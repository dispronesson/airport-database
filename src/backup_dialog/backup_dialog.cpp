#include <QFileDialog>
#include <QProcessEnvironment>
#include <QMessageBox>

#include "backup_dialog.h"
#include "ui_backup_dialog.h"

BackupDialog::BackupDialog(const QString &targetName, const QSqlDatabase &db, QWidget *parent)
    : QDialog(parent),
      ui(new Ui::BackupDialog),
      db(db)
{
    ui->setupUi(this);
    ui->progressBar->setEnabled(false);

    setWindowTitle("Бэкап (" + targetName + ")");
    
    browseAction = new QAction(QIcon::fromTheme("folder"), "Выбрать", ui->lineEditFile);
    ui->lineEditFile->addAction(browseAction, QLineEdit::TrailingPosition);

    initConnections();
}

BackupDialog::~BackupDialog() {
    delete ui;
}

void BackupDialog::initConnections() {
    connect(browseAction, &QAction::triggered, this, &BackupDialog::onBrowseClicked);
    connect(ui->comboBoxFormat, &QComboBox::currentIndexChanged, this, &BackupDialog::onIndexChanged);
    connect(ui->pushButtonCancel, &QPushButton::clicked, this, &BackupDialog::reject);
    connect(ui->pushButtonSave, &QPushButton::clicked, this, &BackupDialog::onSaveButton);

    connect(ui->lineEditFile, &QLineEdit::textChanged, this, [this](const QString &text) {
        ui->pushButtonSave->setEnabled(!text.trimmed().isEmpty());
    });

    connect(&proc, &QProcess::errorOccurred, this, [this] {
        ui->progressBar->setEnabled(false); 
    });

    connect(&proc, &QProcess::finished, this, [this] {
        ui->progressBar->setEnabled(false);
    });
}

void BackupDialog::onBrowseClicked() {
    QString fileName = QFileDialog::getSaveFileName(
        this,
        "Сохранить бэкап",
        QDir::homePath(),
        "SQL File (*.sql);;Backup File (*.backup);;All Files (*)"
    );

    if (!fileName.isEmpty()) {
        ui->lineEditFile->setText(fileName);
    }
}

void BackupDialog::onIndexChanged(int index) {
    switch (index) {
        case 0:
            format = Plain;
            break;
        case 1:
            format = Custom;
            break;
        default:
            format = Plain;
            break;
    }
}

void BackupDialog::onSaveButton() {
    ui->progressBar->setEnabled(true);

    QString fileName = ui->lineEditFile->text().trimmed();

    if (!fileName.endsWith(".sql") && !fileName.endsWith(".backup")) {
        if (format == Plain) fileName += ".sql";
        if (format == Custom) fileName += ".backup";
    }

    QStringList args;
    args << "-h" << db.hostName()
         << "-p" << QString::number(db.port())
         << "-U" << db.userName()
         << "-F";

    switch (format) {
        case Plain: args << "p"; break;
        case Custom: args << "c"; break;
        default: args << "p"; break;
    }

    args << "-f" << fileName
         << db.databaseName();

    QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
    env.insert("PGPASSWORD", db.password());
    proc.setProcessEnvironment(env);

    proc.start("pg_dump", args);
    if (!proc.waitForStarted(3000)) {
        QMessageBox::critical(this, "Ошибка", "Не удалось запустить pg_dump");
        return;
    }

    if (!proc.waitForFinished(10000)) {
        proc.kill();
        QMessageBox::critical(this, "Ошибка", "Процесс pg_dump не завершился вовремя");
        return;
    }

    if (proc.exitStatus() != QProcess::NormalExit || proc.exitCode() != 0) {
        QString err = proc.readAllStandardError();
        QMessageBox::critical(this, "Ошибка pg_dump", err);
        return;
    }

    QMessageBox::information(this, "Успех", "Бэкап успешно создан");

    accept();
}