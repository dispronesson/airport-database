#include <QSqlQuery>
#include <QMessageBox>
#include <QSqlError>
#include <QMenu>
#include <QTimer>
#include <QFileDialog>
#include <QSqlRecord>
#include <QInputDialog>

#include <QJsonArray>
#include <QJsonObject>
#include <QJsonDocument>

#include "main_window.h"
#include "ui_main_window.h"
#include "connect_dialog.h"
#include "config.h"
#include "backup_dialog.h"
#include "restore_dialog.h"
#include "object_dialog.h"
#include "column_dialog.h"
#include "smart_table_model.h"
#include "smart_delegate.h"

MainWindow::MainWindow(const QString &connName, QWidget *parent)
    : QMainWindow(parent),
      ui(new Ui::MainWindow),
      connName(connName)
{
    ui->setupUi(this);
    ui->splitter->setSizes({300, 750});

    ui->tableView->setItemDelegate(new SmartDelegate(ui->tableView));
    
    QTimer::singleShot(0, this, [this] {
        db = QSqlDatabase::addDatabase("QPSQL", this->connName);

        if (!connectToDatabase()) {
            qApp->exit();
            return;
        }

        queryModel = new QSqlQueryModel(this);
        ui->tableViewOutput->setModel(queryModel);

        setWindowTitle("База данных " + db.databaseName());
        initTree();
        initTable();
        initConnections();
        show();

        loadSavedQueries();
    });
}

MainWindow::~MainWindow() {
    delete ui;
}

bool MainWindow::connectToDatabase() {
    ConnectDialog dialog(this);

    if (dialog.exec() != QDialog::Accepted) return false;
    if (db.isOpen()) db.close();

    db.setDatabaseName(dialog.databaseName());
    db.setHostName(dialog.host());
    db.setPort(dialog.port());
    db.setUserName(dialog.username());
    db.setPassword(dialog.password());

    if (!db.open()) {
        QMessageBox::critical(this, "Ошибка подключения", db.lastError().text());
        return connectToDatabase();
    }

    return true;
}

void MainWindow::initConnections() {
    connect(ui->treeView, &QTreeView::expanded, this, &MainWindow::onTreeExpanded);
    connect(smartTable, &SmartTableModel::tableLoaded, this, &MainWindow::updateButtonsTable);
    connect(smartTable, &SmartTableModel::unsavedChangesChanged, this, &MainWindow::updateButtonsSave);
    connect(ui->pushButtonAddRow, &QPushButton::clicked, smartTable, &SmartTableModel::appendRow);
    connect(ui->pushButtonSaveToFile, &QPushButton::clicked, this, &MainWindow::onSaveToFileButton);
    connect(ui->pushButtonCancel, &QPushButton::clicked, smartTable, &SmartTableModel::select);
    connect(ui->pushButtonRun, &QPushButton::clicked, this, &MainWindow::runQuery);
    connect(ui->pushButtonClear, &QPushButton::clicked, ui->plainTextEditLog, &QPlainTextEdit::clear);
    connect(ui->pushButtonSaveToFile_2, &QPushButton::clicked, this, &MainWindow::saveResultToCSV);

    connect(ui->pushButtonSaveChanges, &QPushButton::clicked, [this] {
        if (!smartTable->saveChanges()) {
            QMessageBox::critical(this, "Ошибка сохранения", smartTable->lastError().text());
            return;
        }
    });

    connect(ui->plainTextEditQuery, &QPlainTextEdit::textChanged, [this] {
        ui->pushButtonRun->setEnabled(!ui->plainTextEditQuery->toPlainText().trimmed().isEmpty());
    });

    connect(ui->plainTextEditQuery, &QPlainTextEdit::textChanged, [this] {
        ui->pushButtonSave->setEnabled(!ui->plainTextEditQuery->toPlainText().trimmed().isEmpty());
    });

    connect(ui->tableView->selectionModel(), &QItemSelectionModel::selectionChanged,
            this, &MainWindow::updateDeleteRowButtonState);

    connect(ui->pushButtonDeleteRow, &QPushButton::clicked,
            this, &MainWindow::onDeleteRowButtonClicked);

    connect(ui->treeView->selectionModel(), &QItemSelectionModel::currentChanged,
            this, &MainWindow::onTreeSelectionChanged);
    connect(ui->treeView, &QTreeView::customContextMenuRequested,
            this, &MainWindow::onTreeContextMenu);
    
    connect(ui->pushButtonRefresh, &QPushButton::clicked, [this] {
        loadTable(smartTable->getSchema(), smartTable->getTable());
    });

    connect(ui->listWidgetQuery, &QListWidget::itemClicked, this, [this](QListWidgetItem *item){
        if (!item) return;
        QString sql = item->data(Qt::UserRole).toString();
        ui->plainTextEditQuery->setPlainText(sql);
    });

    connect(ui->pushButtonSave, &QPushButton::clicked, [this] {
        QString sql = ui->plainTextEditQuery->toPlainText().trimmed();
        if (sql.isEmpty()) return;

        QInputDialog inputDialog(this);
        inputDialog.setWindowTitle("Сохранить запрос");
        inputDialog.setLabelText("Введите имя запроса:");
        inputDialog.setOkButtonText("Сохранить");
        inputDialog.setCancelButtonText("Отмена");
        inputDialog.setModal(true);
        inputDialog.resize(400, 150);

        if (inputDialog.exec() == QDialog::Accepted) {
            saveQuery(inputDialog.textValue(), sql);
        }
    });
}

void MainWindow::initTree() {
    auto tree = ui->treeView;
    QStandardItemModel *model = new QStandardItemModel(this);

    tree->setModel(model);
    tree->header()->hide();
    tree->setEditTriggers(QAbstractItemView::NoEditTriggers);
    tree->setContextMenuPolicy(Qt::CustomContextMenu);

    loadDatabaseAndSchemas();
}

void MainWindow::initTable() {
    auto table = ui->tableView;
    smartTable = new SmartTableModel(this, db);
    table->setModel(smartTable);

    table->setHorizontalScrollMode(QAbstractItemView::ScrollPerPixel);
    table->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    smartTable->setEditStrategy(QSqlTableModel::OnManualSubmit);
}

void MainWindow::onTreeExpanded(const QModelIndex &index) {
    auto model = static_cast<QStandardItemModel *>(ui->treeView->model());
    QStandardItem *item = model->itemFromIndex(index);

    if (!item || item->rowCount() != 1) return;

    QStandardItem *child = item->child(0);
    if (!child->data(TreeRoles::LazyRole).toBool()) return;

    item->removeRow(0);
    
    TreeNodeType nodeType = item->data(TreeRoles::NodeTypeRole).value<TreeNodeType>();
    switch (nodeType) {
        case TreeNodeType::Schema:
            loadTables(item, item->data(TreeRoles::ObjectNameRole).toString());
            break;
        case TreeNodeType::Table:
            loadColumns(
                item,
                item->parent()->data(TreeRoles::ObjectNameRole).toString(),
                item->data(TreeRoles::ObjectNameRole).toString()
            );
            break;
        case TreeNodeType::Database:
        case TreeNodeType::Column:
        default: break;
    }
}

void MainWindow::onTreeSelectionChanged(const QModelIndex &current, const QModelIndex &) {
    auto model = static_cast<QStandardItemModel *>(ui->treeView->model());
    QStandardItem *item = model->itemFromIndex(current);
    if (!item) return;

    TreeNodeType nodeType = item->data(TreeRoles::NodeTypeRole).value<TreeNodeType>();
    if (nodeType != TreeNodeType::Table) return;

    QStandardItem *schemaItem = item->parent();
    if (!schemaItem) return;

    QString tableName = item->data(TreeRoles::ObjectNameRole).toString();
    QString schemaName = schemaItem->data(TreeRoles::ObjectNameRole).toString();

    if (!hasColumns(schemaName, tableName)) {
        smartTable->clear();
        ui->labelTable->clear();
        return;
    }

    loadTable(schemaName, tableName);
}

void MainWindow::loadDatabaseAndSchemas() {
    auto tree = ui->treeView;
    auto model = static_cast<QStandardItemModel *>(ui->treeView->model());

    QString dbName = db.databaseName();
    QStandardItem *dbItem = new QStandardItem(dbName);
    dbItem->setData(QVariant::fromValue(TreeNodeType::Database), TreeRoles::NodeTypeRole);
    dbItem->setData(dbName, TreeRoles::ObjectNameRole);
    model->appendRow(dbItem);

    QSqlQuery q(db);
    q.prepare(R"(
        SELECT nspname
        FROM pg_namespace
        WHERE nspname NOT LIKE 'pg_%' AND nspname <> 'information_schema'
        ORDER BY nspname
    )");
                         
    if (!q.exec()) {
        QMessageBox::critical(this, "Ошибка получения схем", q.lastError().text());
        return;
    }

    while (q.next()) {
        QString schemaName = q.value(0).toString();
        QStandardItem *schemaItem = new QStandardItem(schemaName);
        schemaItem->setData(QVariant::fromValue(TreeNodeType::Schema), TreeRoles::NodeTypeRole);
        schemaItem->setData(schemaName, TreeRoles::ObjectNameRole);
        dbItem->appendRow(schemaItem);

        QStandardItem *tablePlaceholder = new QStandardItem;
        tablePlaceholder->setData(QVariant::fromValue(TreeNodeType::Table), TreeRoles::NodeTypeRole);
        tablePlaceholder->setData(true, TreeRoles::LazyRole);
        schemaItem->appendRow(tablePlaceholder);
    }

    tree->expand(model->indexFromItem(dbItem));
}

void MainWindow::loadTables(QStandardItem *schemaItem, const QString &schema) {
    QSqlQuery q(db);
    q.prepare(R"(
        SELECT tablename
        FROM pg_tables
        WHERE schemaname = :schema
        ORDER BY tablename
    )");
    q.bindValue(":schema", schema);

    if (!q.exec()) {
        QMessageBox::critical(this, "Ошибка получения таблиц", q.lastError().text());
        return;
    }

    while (q.next()) {
        QString tableName = q.value(0).toString();
        QStandardItem *tableItem = new QStandardItem(tableName);
        tableItem->setData(QVariant::fromValue(TreeNodeType::Table), TreeRoles::NodeTypeRole);
        tableItem->setData(tableName, TreeRoles::ObjectNameRole);
        schemaItem->appendRow(tableItem);

        QStandardItem *columnPlaceholder = new QStandardItem;
        columnPlaceholder->setData(QVariant::fromValue(TreeNodeType::Column), TreeRoles::NodeTypeRole);
        columnPlaceholder->setData(true, TreeRoles::LazyRole);
        tableItem->appendRow(columnPlaceholder);
    }
}

void MainWindow::loadTable(const QString &schema, const QString &table) {
    if (!smartTable->setTable(schema, table)) {
        QMessageBox::critical(this, "Ошибка загрузки данных", smartTable->lastError().text());
        return;
    }

    if (!smartTable->select()) {
        QMessageBox::critical(this, "Ошибка загрузки данных", smartTable->lastError().text());
        return;
    }

    ui->labelTable->setText(schema + "." + table);
    ui->tableView->resizeColumnsToContents();
}

void MainWindow::loadColumns(QStandardItem *tableItem, const QString &schema, const QString &table) {
    QSqlQuery q(db);
    q.prepare(R"(
        SELECT column_name, data_type, character_maximum_length,
               numeric_precision, numeric_scale,
               is_nullable, column_default
        FROM information_schema.columns
        WHERE table_schema = :schema AND table_name = :table
        ORDER BY ordinal_position
    )");
    q.bindValue(":schema", schema);
    q.bindValue(":table", table);

    QSet<QString> pkColumns;
    QSqlQuery pkQuery(db);
    pkQuery.prepare(R"(
        SELECT kcu.column_name
        FROM information_schema.table_constraints tc
        JOIN information_schema.key_column_usage kcu
          ON tc.constraint_name = kcu.constraint_name
          AND tc.table_schema = kcu.table_schema
        WHERE tc.constraint_type = 'PRIMARY KEY'
          AND tc.table_schema = :schema
          AND tc.table_name = :table
    )");
    pkQuery.bindValue(":schema", schema);
    pkQuery.bindValue(":table", table);
    if (pkQuery.exec()) {
        while (pkQuery.next()) {
            pkColumns.insert(pkQuery.value(0).toString());
        }
    }

    if (!q.exec()) {
        QMessageBox::critical(this, "Ошибка получения колонок", q.lastError().text());
        return;
    }

    while (q.next()) {
        QString columnName = q.value(0).toString();
        QString dataType = q.value(1).toString();
        QVariant charLen = q.value(2);
        QVariant precision = q.value(3);
        QVariant scale = q.value(4);
        QString isNullable = q.value(5).toString();
        QString defaultVal = q.value(6).toString();

        QString colDesc = columnName + " : " + dataType;
        if (!charLen.isNull()) colDesc += "(" + charLen.toString() + ")";
        if (!precision.isNull()) colDesc += "(" + precision.toString() + "," + scale.toString() + ")";
        
        QStandardItem *columnItem = new QStandardItem(colDesc);
        columnItem->setData(QVariant::fromValue(TreeNodeType::Column), TreeRoles::NodeTypeRole);
        columnItem->setData(columnName, TreeRoles::ObjectNameRole);
        columnItem->setData(dataType, TreeRoles::ColumnTypeRole);
        columnItem->setData(charLen, TreeRoles::ColumnLengthRole);
        columnItem->setData(precision, TreeRoles::ColumnPrecisionRole);
        columnItem->setData(scale, TreeRoles::ColumnScaleRole);
        columnItem->setData(isNullable == "NO", TreeRoles::ColumnNotNullRole);
        columnItem->setData(defaultVal, TreeRoles::ColumnDefaultValueRole);
        columnItem->setData(pkColumns.contains(columnName), TreeRoles::ColumnPrimaryKeyRole);

        tableItem->appendRow(columnItem);
    }
}


void MainWindow::onTreeContextMenu(const QPoint &pos) {
    QModelIndex index = ui->treeView->indexAt(pos);
    if (!index.isValid()) return;

    auto model = static_cast<QStandardItemModel *>(ui->treeView->model());
    QStandardItem *item = model->itemFromIndex(index);
    if (!item) return;

    TreeNodeType type = item->data(TreeRoles::NodeTypeRole).value<TreeNodeType>();

    auto backupDialog = [this, item] {
        BackupDialog dialog(item, db, this);
        dialog.exec();
    };

    auto restoreDialog = [this, item] {
        RestoreDialog dialog(item, db, this);
        if (dialog.exec() == QDialog::Accepted) {
            refreshDatabase();
        }
    };

    QMenu menu(this);

    switch (type) {
        case TreeNodeType::Database:
            menu.addAction("Создать схему", [this, item] { createSchema(item); });
            menu.addAction("Обновить", this, &MainWindow::refreshDatabase);
            menu.addAction("Бэкап", backupDialog);
            menu.addAction("Восстановить", restoreDialog);
            menu.addAction("Отключиться", this, &MainWindow::onDisconnect);
            break;
        case TreeNodeType::Schema:
            menu.addAction("Создать таблицу", [this, item] { createTable(item); });
            menu.addAction("Изменить", [this, item] { modifySchema(item); });
            menu.addAction("Удалить", [this, item] { dropSchema(item); });
            menu.addAction("Бэкап", backupDialog);
            menu.addAction("Восстановить", restoreDialog);
            break;
        case TreeNodeType::Table:
            menu.addAction("Создать столбец", [this, item] { createColumn(item); });
            menu.addAction("Изменить", [this, item] { modifyTable(item); });
            menu.addAction("Удалить", [this, item] { dropTable(item); });
            menu.addAction("Бэкап", backupDialog);
            menu.addAction("Восстановить", restoreDialog);
            break;
        case TreeNodeType::Column:
            menu.addAction("Изменить", [this, item] { modifyColumn(item); });
            menu.addAction("Удалить", [this, item] { dropColumn(item); });
            break;
        default: break;
    }

    menu.exec(ui->treeView->viewport()->mapToGlobal(pos));
}

void MainWindow::refreshDatabase() {
    smartTable->clear();
    auto model = static_cast<QStandardItemModel *>(ui->treeView->model());
    model->clear();
    ui->labelTable->clear();
    loadDatabaseAndSchemas();
}

void MainWindow::cleanupSqlModel() {
    if (smartTable) {
        smartTable->clear();
        ui->labelTable->clear();
        ui->tableView->setModel(nullptr);
        smartTable->deleteLater();
    }
}

void MainWindow::onDisconnect() {
    hide();
    if (connectToDatabase()) {
        cleanupSqlModel();
        initTable();
        refreshDatabase();
    }
    show();
}

void MainWindow::createSchema(QStandardItem *dbItem) {
    ObjectDialog dlg(dbItem, true, this);
    if (dlg.exec() != QDialog::Accepted) return;

    QString schemaName = dlg.name();

    QSqlQuery q(db);
    q.prepare(QString("CREATE SCHEMA \"%1\"").arg(schemaName));
    if (!q.exec()) {
        QMessageBox::critical(this, "Ошибка создания схемы", q.lastError().text());
        return;
    }

    QStandardItem *schemaItem = new QStandardItem(schemaName);
    schemaItem->setData(QVariant::fromValue(TreeNodeType::Schema), TreeRoles::NodeTypeRole);
    schemaItem->setData(schemaName, TreeRoles::ObjectNameRole);
    dbItem->appendRow(schemaItem);

    QStandardItem *placeholder = new QStandardItem;
    placeholder->setData(QVariant::fromValue(TreeNodeType::Table), TreeRoles::NodeTypeRole);
    placeholder->setData(true, TreeRoles::LazyRole);
    schemaItem->appendRow(placeholder);
}

void MainWindow::createTable(QStandardItem *schemaItem) {
    ObjectDialog dlg(schemaItem, true, this);
    if (dlg.exec() != QDialog::Accepted) return;

    QString tableName = dlg.name();
    QString schemaName = schemaItem->data(TreeRoles::ObjectNameRole).toString();

    QSqlQuery q(db);
    q.prepare(QString("CREATE TABLE \"%1\".\"%2\" ()").arg(schemaName).arg(tableName));
    if (!q.exec()) {
        QMessageBox::critical(this, "Ошибка создания таблицы", q.lastError().text());
        return;
    }

    auto child = schemaItem->child(0);
    if ((child && !child->data(TreeRoles::LazyRole).toBool()) || !child) {
        QStandardItem *tableItem = new QStandardItem(tableName);
        tableItem->setData(QVariant::fromValue(TreeNodeType::Table), TreeRoles::NodeTypeRole);
        tableItem->setData(tableName, TreeRoles::ObjectNameRole);
        schemaItem->appendRow(tableItem);

        QStandardItem *placeholder = new QStandardItem;
        placeholder->setData(QVariant::fromValue(TreeNodeType::Column), TreeRoles::NodeTypeRole);
        placeholder->setData(true, TreeRoles::LazyRole);
        tableItem->appendRow(placeholder);
    }
}

void MainWindow::createColumn(QStandardItem *tableItem) {
    ColumnDialog dlg(tableItem, true, this);
    if (dlg.exec() != QDialog::Accepted) return;

    ColumnData data = dlg.columnData();

    QString tableName = tableItem->data(TreeRoles::ObjectNameRole).toString();

    QString schemaName;
    if (tableItem->parent()) {
        schemaName = tableItem->parent()->data(TreeRoles::ObjectNameRole).toString();
    }

    QString sql = QString("ALTER TABLE \"%1\".\"%2\" ADD COLUMN \"%3\"")
              .arg(schemaName)
              .arg(tableName)
              .arg(data.name);

    QString typeStr = data.type;

    if (typeStr == "character varying") {
        typeStr = QString("character varying(%1)").arg(data.length);
    }

    if (typeStr == "numeric") {
        typeStr = QString("numeric(%1,%2)").arg(data.precision).arg(data.scale);
    }

    if (typeStr == "interval") {
        typeStr = QString("interval(%1)").arg(data.precision);
    }

    sql += " " + typeStr;

    if (data.notNull) {
        sql += " NOT NULL";
    }

    if (data.primaryKey) {
        sql += " PRIMARY KEY";
    }

    if (!data.defaultValue.isEmpty()) {
        sql += QString(" DEFAULT %1").arg(data.defaultValue);
    }

    QSqlQuery q(db);
    q.prepare(sql);
    if (!q.exec()) {
        QMessageBox::critical(this, "Ошибка создания столбца", q.lastError().text());
        return;
    }

    auto child = tableItem->child(0);
    if ((child && !child->data(TreeRoles::LazyRole).toBool()) || !child) {
        QString colDesc = data.name + " : " + typeStr;

        QStandardItem *columnItem = new QStandardItem(colDesc);

        columnItem->setData(QVariant::fromValue(TreeNodeType::Column), TreeRoles::NodeTypeRole);
        columnItem->setData(data.name, TreeRoles::ObjectNameRole);
        columnItem->setData(data.type, TreeRoles::ColumnTypeRole);
        columnItem->setData(data.length, TreeRoles::ColumnLengthRole);
        columnItem->setData(data.precision, TreeRoles::ColumnPrecisionRole);
        columnItem->setData(data.scale, TreeRoles::ColumnScaleRole);
        columnItem->setData(data.notNull, TreeRoles::ColumnNotNullRole);
        columnItem->setData(data.defaultValue, TreeRoles::ColumnDefaultValueRole);
        columnItem->setData(data.primaryKey, TreeRoles::ColumnPrimaryKeyRole);

        tableItem->appendRow(columnItem);
    }
}


void MainWindow::modifySchema(QStandardItem *schemaItem) {
    if (!schemaItem || 
        schemaItem->data(TreeRoles::NodeTypeRole).value<TreeNodeType>() != TreeNodeType::Schema)
        return;

    QString oldName = schemaItem->data(TreeRoles::ObjectNameRole).toString();

    ObjectDialog dlg(schemaItem, false, this);
    dlg.setName(oldName);

    if (dlg.exec() != QDialog::Accepted) return;

    QString newName = dlg.name();

    QString safeOldName = oldName;
    safeOldName.replace("\"", "\"\"");
    QString safeNewName = newName;
    safeNewName.replace("\"", "\"\"");

    QSqlQuery q(db);
    if (!q.exec(QString("ALTER SCHEMA \"%1\" RENAME TO \"%2\"").arg(safeOldName).arg(safeNewName))) {
        QMessageBox::critical(this, "Ошибка изменения схемы", q.lastError().text());
        return;
    }

    schemaItem->setText(newName);
    schemaItem->setData(newName, TreeRoles::ObjectNameRole);
}

void MainWindow::modifyTable(QStandardItem *tableItem) {
    if (!tableItem ||
        tableItem->data(TreeRoles::NodeTypeRole).value<TreeNodeType>() != TreeNodeType::Table)
        return;

    QStandardItem *schemaItem = tableItem->parent();
    if (!schemaItem) return;

    QString oldName = tableItem->data(TreeRoles::ObjectNameRole).toString();
    QString schemaName = schemaItem->data(TreeRoles::ObjectNameRole).toString();

    ObjectDialog dlg(tableItem, false, this);
    dlg.setName(oldName);

    if (dlg.exec() != QDialog::Accepted) return;

    QString newName = dlg.name();

    QString safeOldName = oldName;
    safeOldName.replace("\"", "\"\"");
    QString safeNewName = newName;
    safeNewName.replace("\"", "\"\"");

    QString safeSchemaName = schemaName;
    safeSchemaName.replace("\"", "\"\"");

    QSqlQuery q(db);
    if (!q.exec(QString("ALTER TABLE \"%1\".\"%2\" RENAME TO \"%3\"")
                .arg(safeSchemaName).arg(safeOldName).arg(safeNewName))) {
        QMessageBox::critical(this, "Ошибка переименования таблицы", q.lastError().text());
        return;
    }

    tableItem->setText(newName);
    tableItem->setData(newName, TreeRoles::ObjectNameRole);
}

void MainWindow::modifyColumn(QStandardItem *columnItem) {
    if (!columnItem ||
        columnItem->data(TreeRoles::NodeTypeRole).value<TreeNodeType>() != TreeNodeType::Column)
        return;

    QStandardItem *tableItem = columnItem->parent();
    if (!tableItem) return;

    QStandardItem *schemaItem = tableItem->parent();
    if (!schemaItem) return;

    QString tableName = tableItem->data(TreeRoles::ObjectNameRole).toString();
    QString schemaName = schemaItem->data(TreeRoles::ObjectNameRole).toString();
    QString oldName = columnItem->data(TreeRoles::ObjectNameRole).toString();

    ColumnData oldData = getColumnDataFromItem(columnItem);

    ColumnDialog dialog(columnItem, false, this);
    dialog.setColumnData(oldData);

    if (dialog.exec() != QDialog::Accepted) return;

    ColumnData newData = dialog.columnData();

    if (!db.transaction()) {
        QMessageBox::critical(this, "Ошибка", "Не удалось начать транзакцию");
        return;
    }

    QString sqlBase = QString("ALTER TABLE \"%1\".\"%2\"").arg(schemaName).arg(tableName);
    QSqlQuery q(db);

    if (oldName != newData.name) {
        QString safeOldName = oldData.name; safeOldName.replace("\"", "\"\"");
        QString safeNewName = newData.name; safeNewName.replace("\"", "\"\"");
        if (!q.exec(QString("%1 RENAME COLUMN \"%2\" TO \"%3\"").arg(sqlBase).arg(safeOldName).arg(safeNewName))) {
            QMessageBox::critical(this, "Ошибка переименования столбца", q.lastError().text());
            db.rollback();
            return;
        }
        oldName = newData.name;
    }

    QString typeStr = newData.type;
    if (typeStr.startsWith("character varying"))
        typeStr = QString("character varying(%1)").arg(newData.length);
    else if (typeStr == "numeric")
        typeStr = QString("numeric(%1,%2)").arg(newData.precision).arg(newData.scale);
    else if (typeStr == "interval")
        typeStr = QString("interval(%1)").arg(newData.precision);

    if (!q.exec(QString("%1 ALTER COLUMN \"%2\" TYPE %3").arg(sqlBase).arg(oldName).arg(typeStr))) {
        QMessageBox::critical(this, "Ошибка изменения типа", q.lastError().text());
        db.rollback();
        return;
    }

    QString nullSql = newData.notNull ? "SET NOT NULL" : "DROP NOT NULL";
    if (!q.exec(QString("%1 ALTER COLUMN \"%2\" %3").arg(sqlBase).arg(oldName).arg(nullSql))) {
        QMessageBox::critical(this, "Ошибка изменения NULL", q.lastError().text());
        db.rollback();
        return;
    }

    if (!newData.defaultValue.isEmpty()) {
        if (!q.exec(QString("%1 ALTER COLUMN \"%2\" SET DEFAULT %3").arg(sqlBase).arg(oldName).arg(newData.defaultValue))) {
            QMessageBox::critical(this, "Ошибка изменения DEFAULT", q.lastError().text());
            db.rollback();
            return;
        }
    } else {
        q.exec(QString("%1 ALTER COLUMN \"%2\" DROP DEFAULT").arg(sqlBase).arg(oldName));
    }

    if (!db.commit()) {
        QMessageBox::critical(this, "Ошибка", "Не удалось завершить транзакцию: " + db.lastError().text());
        return;
    }

    QString colDesc = newData.name + " : " + newData.type;

    if (newData.type == "character varying") colDesc += "(" + QString::number(newData.length) + ")";
    else if (newData.type == "numeric" || newData.type == "interval") {
        colDesc += "(" + QString::number(newData.precision) + "," + QString::number(newData.scale) + ")";
    }

    columnItem->setText(colDesc);
    columnItem->setData(newData.name, TreeRoles::ObjectNameRole);
    columnItem->setData(newData.type, TreeRoles::ColumnTypeRole);
    columnItem->setData(newData.length, TreeRoles::ColumnLengthRole);
    columnItem->setData(newData.precision, TreeRoles::ColumnPrecisionRole);
    columnItem->setData(newData.scale, TreeRoles::ColumnScaleRole);
    columnItem->setData(newData.notNull, TreeRoles::ColumnNotNullRole);
    columnItem->setData(newData.defaultValue, TreeRoles::ColumnDefaultValueRole);
}

bool MainWindow::hasColumns(const QString &schema, const QString &table) {
    QSqlQuery q(db);
    q.prepare(R"(
        SELECT COUNT(*)
        FROM information_schema.columns
        WHERE table_schema = :schema AND table_name = :table
    )");

    q.bindValue(":schema", schema);
    q.bindValue(":table", table);

    q.exec();
    q.next();

    return q.value(0).toInt() > 0;
}

void MainWindow::clearTableViewIfNeeded(const QString &schema, const QString &table) {
    if (!smartTable) return;

    QString current = ui->labelTable->text();

    if (table.isEmpty()) {
        if (current.startsWith(schema + ".")) {
            smartTable->clear();
            ui->labelTable->clear();
        }
    } else {
        if (current == schema + "." + table) {
            smartTable->clear();
            ui->labelTable->clear();
        }
    }
}

bool MainWindow::confirmDrop(const QString &text) {
    QMessageBox msg(this);
    msg.setIcon(QMessageBox::Question);
    msg.setWindowTitle("Подтверждение удаления");
    msg.setText(text);

    QPushButton *btnYes = msg.addButton("Да", QMessageBox::YesRole);
    QPushButton *btnNo  = msg.addButton("Нет", QMessageBox::NoRole);

    btnYes->setIcon(QIcon(":/images/check.svg"));
    btnNo->setIcon(QIcon(":/images/cancel.svg"));

    msg.setDefaultButton(btnNo);
    msg.exec();

    return msg.clickedButton() == btnYes;
}

void MainWindow::dropSchema(QStandardItem *schemaItem) {
    if (!schemaItem) return;

    QString schema = schemaItem->data(TreeRoles::ObjectNameRole).toString();

    QString text = QString(
        "Вы действительно хотите удалить схему %1?\n"
        "Все объекты внутри будут удалены.\n"
        "Это действие нельзя отменить."
    ).arg(schema);;

    if (!confirmDrop(text)) return;

    QSqlQuery q(db);
    q.prepare(QString("DROP SCHEMA \"%1\" CASCADE").arg(schema));

    if (!q.exec()) {
        QMessageBox::critical(this, "Ошибка удаления схемы", q.lastError().text());
        return;
    }

    if (auto parent = schemaItem->parent()) {
        parent->removeRow(schemaItem->row());
    }

    clearTableViewIfNeeded(schema);
}

void MainWindow::dropTable(QStandardItem *tableItem) {
    if (!tableItem) return;

    auto schemaItem = tableItem->parent();
    if (!schemaItem) return;

    QString schema = schemaItem->data(TreeRoles::ObjectNameRole).toString();
    QString table = tableItem->data(TreeRoles::ObjectNameRole).toString();

    QString text = QString(
        "Вы действительно хотите удалить таблицу %1?\n"
        "Все объекты внутри будут удалены.\n"
        "Это действие нельзя отменить."
    ).arg(table);

    if (!confirmDrop(text)) return;

    QSqlQuery q(db);
    q.prepare(QString("DROP TABLE \"%1\".\"%2\" CASCADE").arg(schema, table));

    if (!q.exec()) {
        QMessageBox::critical(this, "Ошибка удаления таблицы", q.lastError().text());
        return;
    }

    schemaItem->removeRow(tableItem->row());

    clearTableViewIfNeeded(schema, table);
}

void MainWindow::dropColumn(QStandardItem *columnItem) {
    if (!columnItem) return;

    auto tableItem = columnItem->parent();
    if (!tableItem) return;

    auto schemaItem = tableItem->parent();
    if (!schemaItem) return;

    QString schema = schemaItem->data(TreeRoles::ObjectNameRole).toString();
    QString table = tableItem->data(TreeRoles::ObjectNameRole).toString();
    QString column = columnItem->data(TreeRoles::ObjectNameRole).toString();

    QString text = QString(
        "Вы действительно хотите удалить столбец %1?\n"
        "Это действие нельзя отменить."
    ).arg(column);

    if (!confirmDrop(text)) return;

    QSqlQuery q(db);
    q.prepare(QString("ALTER TABLE \"%1\".\"%2\" DROP COLUMN \"%3\" CASCADE")
          .arg(schema, table, column));

    if (!q.exec()) {
        QMessageBox::critical(this, "Ошибка удаления столбца", q.lastError().text());
        return;
    }

    tableItem->removeRow(columnItem->row());

    QString labelTable = schema + "." + table;
    if (ui->labelTable->text() == labelTable) {
        loadTable(schema, table);
    }
}

ColumnData MainWindow::getColumnDataFromItem(QStandardItem *columnItem) {
    ColumnData data;
    data.name = columnItem->data(TreeRoles::ObjectNameRole).toString();
    data.type = columnItem->data(TreeRoles::ColumnTypeRole).toString();
    data.length = columnItem->data(TreeRoles::ColumnLengthRole).toInt();
    data.precision = columnItem->data(TreeRoles::ColumnPrecisionRole).toInt();
    data.scale = columnItem->data(TreeRoles::ColumnScaleRole).toInt();
    data.notNull = columnItem->data(TreeRoles::ColumnNotNullRole).toBool();
    data.primaryKey = columnItem->data(TreeRoles::ColumnPrimaryKeyRole).toBool();
    data.defaultValue = columnItem->data(TreeRoles::ColumnDefaultValueRole).toString();
    return data;
}

void MainWindow::updateDeleteRowButtonState() {
    QModelIndexList selected = ui->tableView->selectionModel()->selectedIndexes();
    QSet<int> fullySelectedRows;

    for (const QModelIndex &idx : selected) {
        int row = idx.row();
        bool rowFullySelected = true;

        for (int col = 0; col < smartTable->columnCount(); ++col) {
            if (!ui->tableView->selectionModel()->isSelected(smartTable->index(row, col))) {
                rowFullySelected = false;
                break;
            }
        }

        if (rowFullySelected) fullySelectedRows.insert(row);
    }

    ui->pushButtonDeleteRow->setEnabled(!fullySelectedRows.isEmpty());
}

void MainWindow::onDeleteRowButtonClicked()  {
    QModelIndexList selected = ui->tableView->selectionModel()->selectedRows();
    if (selected.isEmpty()) return;
    smartTable->toggleDeleteRows(selected);
}

void MainWindow::updateButtonsTable(bool hasData) {
    ui->pushButtonAddRow->setEnabled(hasData);
    ui->pushButtonRefresh->setEnabled(hasData);
    ui->pushButtonSaveToFile->setEnabled(hasData);
}

void MainWindow::onSaveToFileButton() {
    if (!smartTable) return;

    QString fileName = QFileDialog::getSaveFileName(
        this,
        "Сохранить таблицу",
        QDir::homePath(),
        "CSV files (*.csv);;All Files (*)"
    );

    if (fileName.isEmpty()) return;

    exportTableToCsv(fileName);
}

void MainWindow::exportTableToCsv(const QString &fileName) {
    QFile file(fileName);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text)) {
        QMessageBox::warning(this, "Ошибка", "Не удалось открыть файл");
        return;
    }

    QTextStream out(&file);
    QSqlQuery q(db);

    QString sql = "SELECT * FROM " + smartTable->sqlTableName();
    if (!q.exec(sql)) {
        QMessageBox::critical(this, "Ошибка", q.lastError().text());
        return;
    }

    QSqlRecord rec = q.record();

    // header
    for (int i = 0; i < rec.count(); ++i) {
        if (i) out << ",";
        out << "\"" << rec.fieldName(i) << "\"";
    }
    out << "\n";

    // rows
    while (q.next()) {
        for (int i = 0; i < rec.count(); ++i) {
            if (i) out << ",";
            out << "\"" << q.value(i).toString().replace("\"", "\"\"") << "\"";
        }
        out << "\n";
    }

    file.close();
    QMessageBox::information(this, "Готово", "Таблица сохранена");
}

void MainWindow::updateButtonsSave(bool hasChanges) {
    ui->pushButtonSaveChanges->setEnabled(hasChanges);
    ui->pushButtonCancel->setEnabled(hasChanges);
}

void MainWindow::runQuery() {
    QString sql = ui->plainTextEditQuery->toPlainText().trimmed();
    if (sql.isEmpty()) return;

    QSqlQuery query(db);
    if (!query.exec(sql)) {
        ui->plainTextEditLog->appendPlainText("Ошибка: " + query.lastError().text());
        ui->stackedWidget->setCurrentIndex(1);
        queryModel->setQuery(""),
        updateSaveButtonState();
        return;
    }

    if (query.isSelect()) {
        queryModel->setQuery(std::move(query));
        ui->stackedWidget->setCurrentIndex(0);
        ui->tableViewOutput->resizeColumnsToContents();
    } else {
        ui->plainTextEditLog->appendPlainText(
            QString("Команда выполнена. Затронуто строк: %1").arg(query.numRowsAffected())
        );
        ui->stackedWidget->setCurrentIndex(1);
        queryModel->setQuery("");
    }

    updateSaveButtonState();
}

void MainWindow::updateSaveButtonState() {
    QAbstractItemModel* model = ui->tableViewOutput->model();
    bool hasData = model && model->rowCount() > 0;
    ui->pushButtonSaveToFile_2->setEnabled(hasData);
}

void MainWindow::saveResultToCSV() {
    QAbstractItemModel* model = ui->tableViewOutput->model();
    if (!model || model->rowCount() == 0) return;

    QString fileName = QFileDialog::getSaveFileName(
        this, 
        "Сохранить результат", 
        QDir::homePath(), 
        "CSV files (*.csv);;All files (*)"
    );
    
    if (fileName.isEmpty()) return;

    QFile file(fileName);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text)) {
        QMessageBox::warning(this, "Ошибка", "Не удалось открыть файл для записи");
        return;
    }

    QTextStream out(&file);

    QStringList headers;
    for (int col = 0; col < model->columnCount(); ++col) {
        headers << model->headerData(col, Qt::Horizontal).toString();
    }
    out << headers.join(",") << "\n";

    for (int row = 0; row < model->rowCount(); ++row) {
        QStringList rowData;
        for (int col = 0; col < model->columnCount(); ++col) {
            QVariant data = model->data(model->index(row, col));
            QString cell = data.toString();

            if (cell.contains(',') || cell.contains('"')) {
                cell.replace("\"", "\"\"");
                cell = "\"" + cell + "\"";
            }
            rowData << cell;
        }
        out << rowData.join(",") << "\n";
    }

    file.close();
    QMessageBox::information(this, "Готово", "Результат успешно сохранен");
}

QString MainWindow::getQueriesFilePath() const {
    return QDir::homePath() + "/.config/example/quires.json";
}

void MainWindow::loadSavedQueries() {
    ui->listWidgetQuery->clear();

    QFile file(getQueriesFilePath());
    if (!file.open(QIODevice::ReadOnly)) {
        QMessageBox::warning(
            this,
            "Ошибка открытия",
            "Не удалось открыть файл с запросами"
        );
        return;
    }

    QJsonDocument doc = QJsonDocument::fromJson(file.readAll());
    QJsonArray arr = doc.array();

    for (const QJsonValue &val : arr) {
        QJsonObject obj = val.toObject();
        QListWidgetItem *item = new QListWidgetItem(obj["name"].toString(), ui->listWidgetQuery);
        item->setData(Qt::UserRole, obj["query"].toString());
    }

    file.close();
}

void MainWindow::saveQuery(const QString &name, const QString &sql) {
    if (name.isEmpty() || sql.isEmpty()) return;

    QFile file(getQueriesFilePath());
    QJsonArray arr;

    if (file.open(QIODevice::ReadOnly)) {
        QJsonDocument doc = QJsonDocument::fromJson(file.readAll());
        arr = doc.array();
        file.close();
    }

    QJsonObject newQuery;
    newQuery["name"] = name;
    newQuery["query"] = sql;
    arr.append(newQuery);

    // Сохраняем обратно
    if (file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        file.write(QJsonDocument(arr).toJson(QJsonDocument::Indented));
        file.close();
    }

    // Обновляем список на экране
    QListWidgetItem *item = new QListWidgetItem(name, ui->listWidgetQuery);
    item->setData(Qt::UserRole, sql);
}
