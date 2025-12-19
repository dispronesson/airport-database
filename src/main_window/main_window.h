#ifndef MAIN_WINDOW_H
#define MAIN_WINDOW_H

#include <QMainWindow>
#include <QSqlDatabase>
#include <QStandardItemModel>
#include <QStandardItem>
#include <QSqlTableModel>
#include <QSqlQueryModel>

namespace Ui { class MainWindow; }

struct ColumnData;
class SmartTableModel;

class MainWindow : public QMainWindow {
    Q_OBJECT

public:
    explicit MainWindow(const QString &connName, QWidget *parent = nullptr);
    ~MainWindow() override;

private:
    void initConnections();
    bool connectToDatabase();
    void initTree();
    void initTable();

    void onTreeExpanded(const QModelIndex &index);
    void onTreeSelectionChanged(const QModelIndex &current, const QModelIndex &);

    void loadDatabaseAndSchemas();
    void loadTables(QStandardItem *schemaItem, const QString &schema);
    void loadTable(const QString &schema, const QString &table);
    void loadColumns(QStandardItem *tableItem, const QString &schema, const QString &table);
    void cleanupSqlModel();

    void createSchema(QStandardItem *dbItem);
    void createTable(QStandardItem *schemaItem);
    void createColumn(QStandardItem *columnItem);

    void modifySchema(QStandardItem *schemaItem);
    void modifyTable(QStandardItem *tableItem);
    void modifyColumn(QStandardItem *columnItem);

    void dropSchema(QStandardItem *schemaItem);
    void dropTable(QStandardItem *tableItem);
    void dropColumn(QStandardItem *columnItem);

    void onTreeContextMenu(const QPoint &pos);
    void refreshDatabase();
    void onDisconnect();
    void clearTableViewIfNeeded(const QString &schema, const QString &table = QString()); 

    bool hasColumns(const QString &schema, const QString &table);
    bool confirmDrop(const QString &text);
    ColumnData getColumnDataFromItem(QStandardItem *columnItem);

    void updateDeleteRowButtonState();
    void onDeleteRowButtonClicked();
    void updateButtonsTable(bool hasData);
    void onSaveToFileButton();
    void exportTableToCsv(const QString &fileName);
    void updateButtonsSave(bool hasChanges);

    void runQuery();
    void updateSaveButtonState();
    void saveResultToCSV();

    QString getQueriesFilePath() const;
    void loadSavedQueries();
    void saveQuery(const QString &name, const QString &sql);

    Ui::MainWindow *ui;
    QSqlDatabase db;
    SmartTableModel *smartTable;
    QSqlQueryModel *queryModel;

    QString connName;
};

#endif //  MAIN_WINDOW_H