#include <QCompleter>
#include <QAbstractItemView>

#include "column_dialog.h"
#include "ui_column_dialog.h"

ColumnDialog::ColumnDialog(QStandardItem *item, bool isNew, QWidget *parent)
    : QDialog(parent),
      ui(new Ui::ColumnDialog),
      isNew(isNew)
{
    ui->setupUi(this);
    setFixedSize(size());

    nodeType = item->data(TreeRoles::NodeTypeRole).value<TreeNodeType>();
    objName = item->data(TreeRoles::ObjectNameRole).toString();

    QRegularExpression rx("^[A-Za-z_][A-Za-z0-9_]{0,62}$");
    validator = new QRegularExpressionValidator(rx, this);
    ui->lineEditName->setValidator(validator);

    updateDialog();
    initComboBoxDataType();
    initConnections();
}

ColumnDialog::~ColumnDialog() {
    delete ui;
}

ColumnData ColumnDialog::columnData() const {
    return data;
}

void ColumnDialog::setColumnData(const ColumnData &data) {
    ui->lineEditName->setText(data.name);
    ui->comboBoxDataType->setCurrentText(data.type);
    ui->spinBoxLength->setValue(data.length);
    ui->spinBoxPrecision->setValue(data.precision);
    ui->spinBoxScale->setValue(data.scale);
    ui->checkBoxNull->setChecked(data.notNull);
    ui->checkBoxPrimaryKey->setChecked(data.primaryKey);
    ui->lineEditDefault->setText(data.defaultValue);

    if (!isNew) {
        ui->checkBoxPrimaryKey->setEnabled(false);
        if (data.type == "serial" || data.type == "bigserial" || data.type == "smallserial")
            ui->comboBoxDataType->setEnabled(false);
    }
}


void ColumnDialog::initComboBoxDataType() {
    QStringList types = {
        "bigint", "integer", "smallint", "numeric",
        "real", "double precision", "character varying", "text",
        "boolean", "date", "timestamp", "interval",
        "serial", "bigserial", "smallserial"
    };

    types.sort();

    ui->comboBoxDataType->addItems(types);
    ui->comboBoxDataType->setEditable(true);

    auto view = ui->comboBoxDataType->view();
    view->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
}

void ColumnDialog::initConnections() {
    connect(ui->pushButtonCancel, &QPushButton::clicked, this, &QDialog::reject);

    connect(ui->lineEditName, &QLineEdit::textChanged,
            this, &ColumnDialog::updateActionButton);

    connect(ui->pushButtonAction, &QPushButton::clicked, 
            this, &ColumnDialog::onActionButtonClicked);

    connect(ui->comboBoxDataType, &QComboBox::currentTextChanged, 
            this, &ColumnDialog::onCurrentTextChanged);

    connect(ui->spinBoxPrecision, &QSpinBox::valueChanged, 
            [this](int val) { ui->spinBoxScale->setMaximum(val); });
}

void ColumnDialog::onCurrentTextChanged(const QString &type) {
    bool isVarchar = (type == "character varying");
    bool isNumeric = (type == "numeric");
    bool isInterval = (type == "interval");

    ui->spinBoxLength->setEnabled(isVarchar);
    ui->spinBoxPrecision->setEnabled(isNumeric || isInterval);
    ui->spinBoxScale->setEnabled(isNumeric);
}

void ColumnDialog::updateDialog() {
    if (isNew) {
        ui->pushButtonAction->setText("Создать");
        ui->pushButtonAction->setIcon(QIcon::fromTheme("document-new"));
        
        switch (nodeType) {
            case TreeNodeType::Table:
                setWindowTitle("Создать столбец");
                break;
            case TreeNodeType::Database:
            case TreeNodeType::Schema:
            case TreeNodeType::Column:
            default: break;
        }
    } else {
        ui->pushButtonAction->setText("Сохранить");
        ui->pushButtonAction->setIcon(QIcon::fromTheme("document-save"));

        switch (nodeType) {
            case TreeNodeType::Column:
                setWindowTitle("Изменить " + objName);
                break;
            case TreeNodeType::Schema:
            case TreeNodeType::Table:
            case TreeNodeType::Database:
            default: break;
        }
    }
}

void ColumnDialog::updateActionButton() {
    QString text = ui->lineEditName->text().trimmed();
    ui->pushButtonAction->setEnabled(!text.isEmpty());
}

void ColumnDialog::onActionButtonClicked() {
    data.name = ui->lineEditName->text().trimmed();
    data.type = ui->comboBoxDataType->currentText();
    data.length = ui->spinBoxLength->value();
    data.precision = ui->spinBoxPrecision->value();
    data.scale = ui->spinBoxScale->value();
    data.notNull = ui->checkBoxNull->isChecked();
    data.primaryKey = ui->checkBoxPrimaryKey->isChecked();
    data.defaultValue = ui->lineEditDefault->text().trimmed();

    accept();
}