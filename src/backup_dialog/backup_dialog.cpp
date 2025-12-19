#include <QFileDialog>
#include <QProcessEnvironment>
#include <QMessageBox>
#include <QCloseEvent>

#include "backup_dialog.h"
#include "ui_backup_dialog.h"

BackupDialog::BackupDialog(QStandardItem *item, const QSqlDatabase &db, QWidget *parent)
    : QDialog(parent),
      ui(new Ui::BackupDialog),
      db(db)
{
    ui->setupUi(this);
    setFixedSize(size());

    nodeType = item->data(TreeRoles::NodeTypeRole).value<TreeNodeType>();
    objName  = item->data(TreeRoles::ObjectNameRole).toString();

    if (nodeType == TreeNodeType::Table && item->parent()) {
        schemaName = item->parent()->data(TreeRoles::ObjectNameRole).toString();
    }

    setupWindowTitle();
    
    browseAction = new QAction(QIcon::fromTheme("folder"), "Выбрать", ui->lineEditFile);
    ui->lineEditFile->addAction(browseAction, QLineEdit::TrailingPosition);

    watchdog = new QTimer(this);
    watchdog->setSingleShot(true);

    initConnections();
}

BackupDialog::~BackupDialog() {
    delete ui;
}

void BackupDialog::setupWindowTitle() {
    QString targetName;

    switch (nodeType) {
        case TreeNodeType::Database: targetName = "База данных: "; break;
        case TreeNodeType::Schema: targetName = "Схема: "; break;
        case TreeNodeType::Table: targetName = "Таблица: "; break;
        case TreeNodeType::Column:
        default: break;
    }

    setWindowTitle("Бэкап (" + targetName + objName + ")");
}

void BackupDialog::initConnections() {
    connect(browseAction, &QAction::triggered, this, &BackupDialog::onBrowseClicked);
    connect(ui->comboBoxFormat, &QComboBox::currentIndexChanged, this, &BackupDialog::onIndexChanged);
    connect(ui->pushButtonSave, &QPushButton::clicked, this, &BackupDialog::onSaveButton);

    connect(ui->pushButtonCancel, &QPushButton::clicked, this, [this] {
        if (tryClose()) reject();
    });

    connect(ui->lineEditFile, &QLineEdit::textChanged, this, [this](const QString &text) {
        ui->pushButtonSave->setEnabled(!text.trimmed().isEmpty());
    });

    connect(&proc, &QProcess::started, this, [this] {
        setRunning(true);
        watchdog->start(10000);
    });

    connect(&proc, &QProcess::errorOccurred, this, [this](QProcess::ProcessError err) {
        watchdog->stop();
        setRunning(false);
        QMessageBox::critical(this, "Ошибка pg_dump", proc.errorString());
    });

    connect(&proc, &QProcess::finished, this,
            [this](int exitCode, QProcess::ExitStatus status) {
        watchdog->stop();
        setRunning(false);

        if (status != QProcess::NormalExit || exitCode != 0) {
            QString err = proc.readAllStandardError();
            QMessageBox::critical(this, "Ошибка pg_dump", err);
            return;
        }

        QMessageBox::information(this, "Готово", "Бэкап успешно создан");
        accept();
    });

    connect(watchdog, &QTimer::timeout, this, [this] {
        if (proc.state() == QProcess::Running) {
            setRunning(false);
            proc.kill();
            QMessageBox::critical(
                this,
                "Ошибка pg_dump",
                "pg_dump не отвечает"
            );
        }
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

    switch (nodeType) {
        case TreeNodeType::Schema:
            args << "-n" << objName; 
            break;
        case TreeNodeType::Table:
            args << "-t" << (schemaName + "." + objName); 
            break;
        case TreeNodeType::Database:
        default: break;
    }

    QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
    env.insert("PGPASSWORD", db.password());
    proc.setProcessEnvironment(env);

    proc.start("pg_dump", args);
}

void BackupDialog::setRunning(bool running) {
    ui->lineEditFile->setEnabled(!running);
    ui->comboBoxFormat->setEnabled(!running);
    ui->pushButtonSave->setEnabled(!running);
    ui->progressBar->setEnabled(running);
}

void BackupDialog::closeEvent(QCloseEvent *event) {
    if (tryClose()) event->accept();
    else event->ignore();
}

bool BackupDialog::tryClose() {
    if (proc.state() != QProcess::Running) return true;

    auto res = QMessageBox::question(
        this,
        "Прервать бэкап?",
        "Бэкап ещё выполняется. Прервать процесс?",
        QMessageBox::Yes | QMessageBox::No,
        QMessageBox::No
    );

    if (res == QMessageBox::No) return false;

    setRunning(false);
    proc.terminate();
    QTimer::singleShot(3000, &proc, &QProcess::kill);

    return true;
}
