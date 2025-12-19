#include "object_dialog.h"
#include "ui_object_dialog.h"
#include <QIcon>

ObjectDialog::ObjectDialog(QStandardItem *item, bool isNew, QWidget *parent)
    : QDialog(parent),
      ui(new Ui::ObjectDialog)
{
    ui->setupUi(this);
    setFixedSize(size());

    nodeType = item->data(TreeRoles::NodeTypeRole).value<TreeNodeType>();
    objName = item->data(TreeRoles::ObjectNameRole).toString();

    QRegularExpression rx("^[A-Za-z_][A-Za-z0-9_]{0,62}$");
    validator = new QRegularExpressionValidator(rx, this);
    ui->lineEditName->setValidator(validator);

    initConnections();
    updateDialog(isNew);
}

ObjectDialog::~ObjectDialog() {
    delete ui;
}

void ObjectDialog::initConnections() {
    connect(ui->lineEditName, &QLineEdit::textChanged,
            this, &ObjectDialog::onTextChanged);

    connect(ui->pushButtonCancel, &QPushButton::clicked, this, &QDialog::reject);
    connect(ui->pushButtonAction, &QPushButton::clicked, this, &QDialog::accept);
}

void ObjectDialog::setName(const QString &name) {
    oldName = name;
    ui->lineEditName->setText(name);
}

QString ObjectDialog::name() const {
    return ui->lineEditName->text().trimmed();
}

void ObjectDialog::updateDialog(bool isNew) {
    if (isNew) {
        ui->pushButtonAction->setText("Создать");
        ui->pushButtonAction->setIcon(QIcon::fromTheme("document-new"));
        
        switch (nodeType) {
            case TreeNodeType::Database:
                setWindowTitle("Создать схему");
                break;
            case TreeNodeType::Schema:
                setWindowTitle("Создать таблицу");
                break;
            case TreeNodeType::Table:
            case TreeNodeType::Column:
            default: break;
        }
    } else {
        ui->pushButtonAction->setText("Сохранить");
        ui->pushButtonAction->setIcon(QIcon::fromTheme("document-save"));

        switch (nodeType) {
            case TreeNodeType::Schema:
            case TreeNodeType::Table:
                setWindowTitle("Изменить " + objName);
                break;
            case TreeNodeType::Database:
            case TreeNodeType::Column:
            default: break;
        }

        
    }
}

void ObjectDialog::onTextChanged() {
    QString text = ui->lineEditName->text().trimmed();
    bool isChanged = (text != oldName);
    ui->pushButtonAction->setEnabled(!text.isEmpty() && isChanged);
}