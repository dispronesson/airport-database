#include <QFileDialog>
#include <QProcessEnvironment>
#include <QMessageBox>
#include <QCloseEvent>

#include "restore_dialog.h"
#include "ui_restore_dialog.h"

RestoreDialog::RestoreDialog(QStandardItem *item, const QSqlDatabase &db, QWidget *parent)
    : QDialog(parent),
      ui(new Ui::RestoreDialog),
      db(db)
{
    ui->setupUi(this);
    setFixedSize(size());

    nodeType = item->data(TreeRoles::NodeTypeRole).value<TreeNodeType>();
    objName = item->data(TreeRoles::ObjectNameRole).toString();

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

RestoreDialog::~RestoreDialog() {
    delete ui;
}

void RestoreDialog::setupWindowTitle() {
    QString targetName;

    switch (nodeType) {
        case TreeNodeType::Database: targetName = "База данных: "; break;
        case TreeNodeType::Schema: targetName = "Схема: "; break;
        case TreeNodeType::Table: targetName = "Таблица: "; break;
        case TreeNodeType::Column:
        default: break;
    }

    setWindowTitle("Восстановление (" + targetName + objName + ")");
}

void RestoreDialog::initConnections() {
    connect(browseAction, &QAction::triggered, this, &RestoreDialog::onBrowseClicked);
    connect(ui->comboBoxFormat, &QComboBox::currentIndexChanged, this, &RestoreDialog::onIndexChanged);
    connect(ui->pushButtonRestore, &QPushButton::clicked, this, &RestoreDialog::onRestoreButton);

    connect(ui->pushButtonCancel, &QPushButton::clicked, this, [this] {
        if (tryClose()) reject();
    });

    connect(ui->lineEditFile, &QLineEdit::textChanged, this, [this](const QString &text) {
        ui->pushButtonRestore->setEnabled(!text.trimmed().isEmpty());
    });

    connect(&proc, &QProcess::started, this, [this] {
        setRunning(true);
        watchdog->start(10000);
    });

    connect(&proc, &QProcess::errorOccurred, this, [this](QProcess::ProcessError err) {
        watchdog->stop();
        setRunning(false);
        QMessageBox::critical(this, "Ошибка", proc.errorString());
    });

    connect(&proc, &QProcess::finished, this,
            [this](int exitCode, QProcess::ExitStatus status) {
        watchdog->stop();
        setRunning(false);

        if (status != QProcess::NormalExit || exitCode != 0) {
            QMessageBox::critical(this, "Ошибка", "Проверьте корректность структуры файла");
            return;
        }

        QMessageBox::information(this, "Готово", "Восстановление выполнено успешно");
        accept();
    });

    connect(watchdog, &QTimer::timeout, this, [this] {
        if (proc.state() == QProcess::Running) {
            setRunning(false);
            proc.kill();
            QMessageBox::critical(
                this,
                "Ошибка",
                "Процесс восстановления не отвечает"
            );
        }
    });
}

void RestoreDialog::onBrowseClicked() {
    QString fileName = QFileDialog::getOpenFileName(
        this,
        "Восстановить",
        QDir::homePath(),
        "Backup File (*.backup);;All Files (*)"
    );

    if (!fileName.isEmpty()) {
        ui->lineEditFile->setText(fileName);
    }
}

void RestoreDialog::onIndexChanged(int index) {
    switch (index) {
        case 0:
            format = Custom;
            break;
        default:
            format = Custom;
            break;
    }
}

void RestoreDialog::onRestoreButton() {
    QString fileName = ui->lineEditFile->text().trimmed();

    QString program;
    QStringList args;

    switch (format) {
        // case Plain:
        //     program = "psql";
        //     args << "-h" << db.hostName()
        //          << "-p" << QString::number(db.port())
        //          << "-U" << db.userName()
        //          << "-d" << db.databaseName()
        //          << "-f" << fileName;
        //     break;

        case Custom:
            program = "pg_restore";
            args << "-h" << db.hostName()
                 << "-p" << QString::number(db.port())
                 << "-U" << db.userName()
                 << "-d" << db.databaseName()
                 << fileName;
            break;
    }

    QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
    env.insert("PGPASSWORD", db.password());
    proc.setProcessEnvironment(env);

    proc.start(program, args);
}

void RestoreDialog::setRunning(bool running) {
    ui->lineEditFile->setEnabled(!running);
    ui->comboBoxFormat->setEnabled(!running);
    ui->pushButtonRestore->setEnabled(!running);
    ui->progressBar->setEnabled(running);
}

void RestoreDialog::closeEvent(QCloseEvent *event) {
    if (tryClose()) event->accept();
    else event->ignore();
}

bool RestoreDialog::tryClose() {
    if (proc.state() != QProcess::Running) return true;

    auto res = QMessageBox::question(
        this,
        "Прервать восстановление?",
        "Восстановление ещё выполняется. Прервать процесс?",
        QMessageBox::Yes | QMessageBox::No,
        QMessageBox::No
    );

    if (res == QMessageBox::No) return false;

    setRunning(false);
    proc.terminate();
    QTimer::singleShot(3000, &proc, &QProcess::kill);

    return true;
}
