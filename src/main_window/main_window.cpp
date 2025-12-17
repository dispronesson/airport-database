#include <QSqlQuery>
#include <QMessageBox>
#include <QSqlError>
#include <QMenu>

#include "main_window.h"
#include "ui_main_window.h"
#include "tree_view.h"
#include "backup_dialog.h"

MainWindow::MainWindow(const QString &connectionName, QWidget *parent)
    : QMainWindow(parent),
      ui(new Ui::MainWindow),
      db(QSqlDatabase::database(connectionName))
{
    ui->setupUi(this);
    setWindowTitle("База данных " + db.databaseName());

    initTree();
    initTable();
    initConnections();

    ui->splitter->setSizes({300, 750});

}

MainWindow::~MainWindow() {
    delete ui;
}

void MainWindow::initConnections() const {
    connect(ui->treeView, &QTreeView::expanded, this, &MainWindow::onTreeExpanded);
    connect(ui->treeView->selectionModel(), &QItemSelectionModel::currentChanged,
            this, &MainWindow::onTreeSelectionChanged);
    connect(ui->treeView, &QTreeView::customContextMenuRequested,
            this, &MainWindow::onTreeContextMenu);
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
    sqlTableModel = new QSqlTableModel(this, db);
    table->setModel(sqlTableModel);

    table->setHorizontalScrollMode(QAbstractItemView::ScrollPerPixel);
    table->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    sqlTableModel->setEditStrategy(QSqlTableModel::OnManualSubmit);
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

    QString fullTableName = schemaName + "." + tableName;

    loadTable(fullTableName);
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

void MainWindow::loadTable(const QString &fullTableName) {
    sqlTableModel->setTable(fullTableName);

    if (!sqlTableModel->select()) {
        QMessageBox::critical(this, "Ошибка загрузки данных", sqlTableModel->lastError().text());
    }

    ui->tableView->resizeColumnsToContents();
}

void MainWindow::loadColumns(QStandardItem *tableItem, const QString &schema, const QString &table) {
    QSqlQuery q(db);
    q.prepare(R"(
        SELECT column_name, data_type, character_maximum_length,
               numeric_precision, numeric_scale
        FROM information_schema.columns
        WHERE table_schema = :schema AND table_name = :table
        ORDER BY ordinal_position
    )");
    q.bindValue(":schema", schema);
    q.bindValue(":table", table);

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

        QString colDesc = columnName + " : " + dataType;
        if (!charLen.isNull()) colDesc += "(" + charLen.toString() + ")";
        if (!precision.isNull()) colDesc += "(" + precision.toString() + "," + scale.toString() + ")";

        QStandardItem *columnItem = new QStandardItem(colDesc);
        columnItem->setData(QVariant::fromValue(TreeNodeType::Column), TreeRoles::NodeTypeRole);
        columnItem->setData(columnName, TreeRoles::ObjectNameRole);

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
    QString objName = item->data(TreeRoles::ObjectNameRole).toString();
    QString targetName;

    switch (type) {
        case TreeNodeType::Database: targetName = "База данных: "; break;
        case TreeNodeType::Schema: targetName = "Схема: "; break;
        case TreeNodeType::Table: targetName = "Таблица: "; break;
        case TreeNodeType::Column:
        default: break;
    }

    auto backupDialog = [this, targetName, objName] {
        BackupDialog dialog(targetName + objName, db, this);
        dialog.exec();
    };

    QMenu menu(this);

    switch (type) {
        case TreeNodeType::Database:
            menu.addAction("Обновить", this, &MainWindow::refreshDatabase);
            menu.addAction("Бэкап", backupDialog);
            break;
        case TreeNodeType::Schema:
        case TreeNodeType::Table:
        case TreeNodeType::Column:
        default: break;
    }

    menu.exec(ui->treeView->viewport()->mapToGlobal(pos));
}

void MainWindow::refreshDatabase() {
    sqlTableModel->setTable("");
    sqlTableModel->clear();
    ui->tableView->reset();

    auto model = static_cast<QStandardItemModel *>(ui->treeView->model());
    model->clear();

    loadDatabaseAndSchemas();
}