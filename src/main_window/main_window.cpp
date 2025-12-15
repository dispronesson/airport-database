#include <QSqlQuery>
#include <QMessageBox>
#include <QSqlError>

#include "main_window.h"
#include "ui_main_window.h"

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

    ui->splitter->setSizes({250, 750});

}

MainWindow::~MainWindow() {
    delete ui;
}

void MainWindow::initConnections() const {
    connect(ui->treeView, &QTreeView::expanded, this, &MainWindow::onTreeExpanded);
    connect(ui->treeView->selectionModel(), &QItemSelectionModel::currentChanged,
            this, &MainWindow::onTreeSelectionChanged);
}

void MainWindow::initTree() {
    auto tree = ui->treeView;
    QStandardItemModel *model = new QStandardItemModel(this);

    tree->setModel(model);
    tree->header()->hide();
    tree->setEditTriggers(QAbstractItemView::NoEditTriggers);

    QStandardItem *dbItem = new QStandardItem(db.databaseName());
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
        dbItem->appendRow(schemaItem);

        QStandardItem *placeholder = new QStandardItem;
        placeholder->setData(true, Qt::UserRole + 1);
        schemaItem->appendRow(placeholder);
    }

    tree->expand(model->indexFromItem(dbItem));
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
    auto model = static_cast<QStandardItemModel*>(ui->treeView->model());
    QStandardItem *item = model->itemFromIndex(index);

    if (!item || item->rowCount() != 1)
        return;

    QStandardItem *child = item->child(0);
    if (!child->data(Qt::UserRole + 1).toBool())
        return;

    item->removeRow(0);
    loadTables(item, item->text());
}

void MainWindow::onTreeSelectionChanged(const QModelIndex &current, const QModelIndex &) {
    auto model = static_cast<QStandardItemModel*>(ui->treeView->model());
    QStandardItem *item = model->itemFromIndex(current);

    if (!item || item->rowCount() > 0) return;

    QStandardItem *schemaItem = item->parent();
    if (!schemaItem) return;

    QString tableName = item->text();
    QString schemaName = schemaItem->text();

    QString fullTableName = schemaName + "." + tableName;

    loadTable(fullTableName);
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
        schemaItem->appendRow(
            new QStandardItem(q.value(0).toString())
        );
    }
}

void MainWindow::loadTable(const QString &fullTableName) {
    sqlTableModel->setTable(fullTableName);

    if (!sqlTableModel->select()) {
        QMessageBox::critical(this, "Ошибка загрузки данных", sqlTableModel->lastError().text());
    }

    ui->tableView->resizeColumnsToContents();
}