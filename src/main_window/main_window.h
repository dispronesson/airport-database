#ifndef MAIN_WINDOW_H
#define MAIN_WINDOW_H

#include <QMainWindow>
#include <QSqlDatabase>
#include <QStandardItemModel>
#include <QStandardItem>
#include <QSqlTableModel>

namespace Ui { class MainWindow; }

class MainWindow : public QMainWindow {
    Q_OBJECT

public:
    explicit MainWindow(const QString &connectionName, QWidget *parent = nullptr);
    ~MainWindow() override;

private:
    void initConnections() const;
    void initTree();
    void initTable();

    void onTreeExpanded(const QModelIndex &index);
    void onTreeSelectionChanged(const QModelIndex &current, const QModelIndex &);

    void loadDatabaseAndSchemas();
    void loadTables(QStandardItem *schemaItem, const QString &schema);
    void loadTable(const QString &fullTableName);
    void loadColumns(QStandardItem *tableItem, const QString &schema, const QString &table);

    void onTreeContextMenu(const QPoint &pos);
    void refreshDatabase();

    Ui::MainWindow *ui;
    QSqlDatabase db;
    QSqlTableModel *sqlTableModel;
};

#endif //  MAIN_WINDOW_H