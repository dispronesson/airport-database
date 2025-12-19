#ifndef SMART_TABLE_MODEL_H
#define SMART_TABLE_MODEL_H

#include <QSqlTableModel>
#include <QSqlError>

#include "config.h"

class SmartTableModel : public QSqlTableModel {
    Q_OBJECT

public:
    explicit SmartTableModel(QObject *parent = nullptr, QSqlDatabase db = QSqlDatabase());

    bool setTable(const QString &schemaName, const QString &tableName);
    bool select();

    QVariant headerData(int section, Qt::Orientation orientation, int role = Qt::DisplayRole) const override;
    Qt::ItemFlags flags(const QModelIndex &index) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    bool setData(const QModelIndex &index, const QVariant &value, int role) override;
    void clear() override;

    void toggleDeleteRows(const QModelIndexList &indexes);
    void appendRow();
    bool saveChanges();

    QSqlError lastError() const { return lastError_; }
    QString getSchema() const { return schema; }
    QString getTable() const { return table; }
    QString sqlTableName() const { return QSqlTableModel::tableName(); }
    const QVector<ColumnData> &columns() const { return columnData; }

signals:
    void tableLoaded(bool hasData);
    void unsavedChangesChanged(bool hasChanges);

private:
    bool deleteMarkedRowsFromDatabase();
    bool insertNewRowsIntoDatabase();
    bool updateModifiedRowsIntoDatabase();

    void checkUnsavedChanges();

    bool unsavedChanges = false;

    QSqlError lastError_;

    QVector<ColumnData> columnData;
    QVector<RowState> rowStates;
    QMap<QPair<int,int>, QVariant> modifiedCells;

    int pkColumn = -1;
    QString pkName;

    QString schema;
    QString table;
};

#endif // SMART_TABLE_MODEL_H