#include <QSqlQuery>
#include <QColor>
#include <QBrush>
#include <QSqlRecord>

#include "smart_table_model.h"

SmartTableModel::SmartTableModel(QObject *parent, QSqlDatabase db)
    : QSqlTableModel(parent, db) 
{}

bool SmartTableModel::setTable(const QString &schemaName, const QString &tableName) {
    columnData.clear();
    pkColumn = -1;
    pkName.clear(); 

    QSqlQuery q(database());
    q.prepare(R"(
        SELECT column_name, data_type, character_maximum_length,
               numeric_precision, numeric_scale
        FROM information_schema.columns
        WHERE table_schema = :schema AND table_name = :table
        ORDER BY ordinal_position
    )");
    q.bindValue(":schema", schemaName);
    q.bindValue(":table", tableName);

    if (!q.exec()) {
        lastError_ = q.lastError();
        qWarning() << "Ошибка:" << lastError_.text();
        return false;
    }

    while (q.next()) {
        ColumnData col;
        col.name = q.value(0).toString();
        col.type = q.value(1).toString();
        col.length = q.value(2).isNull() ? -1 : q.value(2).toInt();
        col.precision = q.value(3).isNull() ? -1 : q.value(3).toInt();
        col.scale = q.value(4).isNull() ? -1 : q.value(4).toInt();

        columnData.append(col);
    }

    QSqlQuery pkQuery(database());
    pkQuery.prepare(R"(
        SELECT kcu.column_name
        FROM information_schema.table_constraints tc
        JOIN information_schema.key_column_usage kcu
        ON tc.constraint_name = kcu.constraint_name
        AND tc.table_schema = kcu.table_schema
        WHERE tc.table_schema = :schema
        AND tc.table_name = :table
        AND tc.constraint_type = 'PRIMARY KEY'
    )");
    pkQuery.bindValue(":schema", schemaName);
    pkQuery.bindValue(":table", tableName);

    if (!pkQuery.exec()) {
        qDebug() << "Error loading columns:" << q.lastError().text();
        return false;
    }

    while (pkQuery.next()) {
        QString pkCol = pkQuery.value(0).toString();
        for (int i = 0; i < columnData.size(); ++i) {
            if (columnData[i].name == pkCol) {
                columnData[i].primaryKey = true;
                pkColumn = i;
                pkName = columnData[i].name;
                break;
            }
        }
    }

    schema = schemaName;
    table = tableName;

    QString sqlName = QString("\"%1\".\"%2\"").arg(schemaName, tableName);
    QSqlTableModel::setTable(sqlName);

    return true;
}

bool SmartTableModel::select() {
    if (pkColumn >= 0) setSort(pkColumn, Qt::AscendingOrder);

    bool ok = QSqlTableModel::select();
    if (!ok) return false;

    int nRows = rowCount();
    rowStates.resize(nRows);
    std::fill(rowStates.begin(), rowStates.end(), RowState::Normal);
    modifiedCells.clear();

    checkUnsavedChanges();
    emit tableLoaded(true);
    return true;
}

QVariant SmartTableModel::headerData(int section, Qt::Orientation orientation, int role) const {
    if (orientation == Qt::Horizontal && role == Qt::DisplayRole && section < columnData.size()) {
        const ColumnData &col = columnData[section];
        QString name = col.name;
        QString type = col.type;

        if (col.length > 0) type += QString("(%1)").arg(col.length);
        else if (col.precision > 0 && col.scale >= 0) type += QString("(%1,%2)").arg(col.precision).arg(col.scale);
        else if (col.precision > 0 && col.scale < 0) type += QString("(%1)").arg(col.precision);

        return QString("%1\n%2").arg(name, type);
    }
    return QSqlTableModel::headerData(section, orientation, role);
}

Qt::ItemFlags SmartTableModel::flags(const QModelIndex &index) const {
    if (!index.isValid())
        return Qt::NoItemFlags;

    Qt::ItemFlags f = QSqlTableModel::flags(index);

    if (rowStates[index.row()] == RowState::MarkedForDelete)
        f &= ~Qt::ItemIsEditable;

    if (index.column() == pkColumn)
        f &= ~Qt::ItemIsEditable;

    return f;
}

QVariant SmartTableModel::data(const QModelIndex &index, int role) const {
    if (!index.isValid())
        return {};

    if (role == Qt::BackgroundRole) {
        RowState state = rowStates[index.row()];

        QPair<int,int> key(index.row(), index.column());
        if (state != RowState::New && modifiedCells.contains(key)) {
            return QBrush(QColor(255, 200, 100));
        }

        switch (state) {
            case RowState::New:
                return QBrush(QColor(200, 255, 200));
            case RowState::MarkedForDelete:
                return QBrush(QColor(255, 150, 150));
            default:
                break;
        }
    }

    return QSqlTableModel::data(index, role);
}

bool SmartTableModel::setData(const QModelIndex &index, const QVariant &value, int role) {
    if (!index.isValid() || role != Qt::EditRole)
        return false;

    int row = index.row();
    int col = index.column();

    if (col == pkColumn) return false;
    if (rowStates[row] == RowState::MarkedForDelete) return false;

    QVariant oldValue = QSqlTableModel::data(index, Qt::EditRole);
    if (oldValue == value) return true;

    QPair<int,int> key(row, col);
    modifiedCells[key] = value;

    if (rowStates[row] == RowState::Normal)
        rowStates[row] = RowState::Modified;

    bool ok = QSqlTableModel::setData(index, value, role);
    if (ok) {
        emit dataChanged(index, index, {Qt::DisplayRole, Qt::BackgroundRole});
        checkUnsavedChanges();
    }

    return ok;
}

void SmartTableModel::toggleDeleteRows(const QModelIndexList &indexes) {
    QList<int> rows;
    for (const QModelIndex &idx : indexes) rows.append(idx.row());
    std::sort(rows.begin(), rows.end(), std::greater<int>());

    for (int row : rows) {
        if (row < 0 || row >= rowStates.size()) continue;

        if (rowStates[row] == RowState::New) {
            removeRow(row);
            rowStates.removeAt(row);
        } else if (rowStates[row] == RowState::MarkedForDelete) {
            rowStates[row] = RowState::Normal;
            emit dataChanged(index(row, 0), index(row, columnCount() - 1));
        } else if (rowStates[row] == RowState::Normal) {
            rowStates[row] = RowState::MarkedForDelete;
            emit dataChanged(index(row, 0), index(row, columnCount() - 1));
        }
    }

    checkUnsavedChanges();
}

void SmartTableModel::appendRow() {
    int row = rowCount();
    insertRow(row);
    rowStates.append(RowState::New);
    emit dataChanged(index(row, 0), index(row, columnCount()-1));
    checkUnsavedChanges();
}

bool SmartTableModel::deleteMarkedRowsFromDatabase() {
    if (pkColumn < 0) {
        qWarning() << "Table has no primary key!";
        return false;
    }

    QList<int> rowsToDelete;
    for (int row = 0; row < rowStates.size(); ++row) {
        if (rowStates[row] == RowState::MarkedForDelete) {
            rowsToDelete.append(row);
        }
    }

    if (rowsToDelete.isEmpty()) return true;

    std::sort(rowsToDelete.begin(), rowsToDelete.end(), std::greater<int>());

    for (int row : rowsToDelete) {
        QVariant pkValue = data(index(row, pkColumn), Qt::DisplayRole);

        QSqlQuery q(database());
        q.prepare(QString("DELETE FROM %1 WHERE \"%2\" = :id")
                  .arg(tableName())
                  .arg(pkName));
        q.bindValue(":id", pkValue);

        if (!q.exec()) {
            lastError_ = q.lastError();
            qWarning() << "Ошибка:" << lastError_.text();
            return false;
        }
    }

    for (int row : rowsToDelete) {
        removeRow(row);
        rowStates.removeAt(row);
    }

    return true;
}

bool SmartTableModel::insertNewRowsIntoDatabase() {
    QList<int> rowsToInsert;
    for (int row = 0; row < rowStates.size(); ++row) {
        if (rowStates[row] == RowState::New) {
            rowsToInsert.append(row);
        }
    }

    if (rowsToInsert.isEmpty()) return true;
    
    for (int row : rowsToInsert) {
        QSqlRecord rec = record(row);
        QStringList columns;
        QStringList placeholders;
        QVariantList values;

        for (int col = 0; col < rec.count(); ++col) {
            const ColumnData &ci = columnData[col];

            if (ci.primaryKey) continue;

            columns << QString("\"%1\"").arg(ci.name);
            placeholders << QString(":p%1").arg(col);
            values << rec.value(col);
        }

        if (columns.isEmpty()) {
            qWarning() << "Cannot insert row" << row
                       << ": no non-PK columns provided";
            return false;
        }

        QSqlQuery q(database());
        q.prepare(QString("INSERT INTO %1 (%2) VALUES (%3)")
                          .arg(tableName())
                          .arg(columns.join(", "))
                          .arg(placeholders.join(", ")));

        for (int i = 0; i < columns.size(); ++i)
            q.bindValue(placeholders[i], values[i]);

        if (!q.exec()) {
            lastError_ = q.lastError();
            qWarning() << "Ошибка:" << lastError_.text();
            return false;
        }
    }

    return true;
}

bool SmartTableModel::updateModifiedRowsIntoDatabase() {
    if (pkColumn < 0) {
        qWarning() << "Table has no primary key!";
        return false;
    }

    QList<int> rowsToModify;
    for (int row = 0; row < rowStates.size(); ++row) {
        if (rowStates[row] == RowState::Modified) {
            rowsToModify.append(row);
        }
    }

    if (rowsToModify.isEmpty()) return true;

    for (int row : rowsToModify) {
        QVariant pkValue = data(index(row, pkColumn), Qt::EditRole);

        QStringList setClauses;
        QMap<QString, QVariant> values;

        for (auto it = modifiedCells.begin(); it != modifiedCells.end(); ++it) {
            if (it.key().first != row) continue;

            int col = it.key().second;
            const ColumnData &ci = columnData[col];

            if (ci.primaryKey) continue;

            QString param = QString(":p%1_%2").arg(row).arg(col);
            setClauses << QString("\"%1\" = %2").arg(ci.name, param);
            values[param] = it.value();
        }

        if (setClauses.isEmpty()) {
            qWarning() << "Cannot update row" << row
                       << ": no non-PK columns provided";
            return false;
        }

        QSqlQuery q(database());
        q.prepare(QString(
            "UPDATE %1 SET %2 WHERE \"%3\" = :pk")
            .arg(tableName())
            .arg(setClauses.join(", "))
            .arg(pkName));

        for (auto it = values.begin(); it != values.end(); ++it)
            q.bindValue(it.key(), it.value());

        q.bindValue(":pk", pkValue);

        if (!q.exec()) {
            lastError_ = q.lastError();
            qWarning() << "Ошибка:" << lastError_.text();
            return false;
        }
    }

    return true;
}

bool SmartTableModel::saveChanges() {
    QSqlDatabase db = database();

    if (!db.transaction()) {
        lastError_ = db.lastError();
        qWarning() << "Ошибка:" << lastError_.text();
        return false;;
    }

    if (!updateModifiedRowsIntoDatabase()) {
        qWarning() << "Ошибка при обновлении изменённых строк";
        db.rollback();
        return false;
    }

    if (!insertNewRowsIntoDatabase()) {
        qWarning() << "Ошибка при вставке новых строк";
        db.rollback();
        return false;
    }

    if (!deleteMarkedRowsFromDatabase()) {
        qWarning() << "Ошибка при удалении помеченных строк";
        db.rollback();
        return false;
    }

    if (!db.commit()) {
        db.rollback();
        lastError_ = db.lastError();
        qWarning() << "Ошибка:" << lastError_.text();
        return false;
    }

    select();

    qDebug() << "Все изменения успешно сохранены";
    return true;
}

void SmartTableModel::clear() {
    QSqlTableModel::clear();
    emit tableLoaded(false);
}

void SmartTableModel::checkUnsavedChanges() {
    bool hasChanges = false;
    for (auto state : rowStates) {  
        if (state != RowState::Normal) {
            hasChanges = true;
            break;
        }
    }

    if (hasChanges != unsavedChanges) {
        unsavedChanges = hasChanges;
        emit unsavedChangesChanged(unsavedChanges);
    }
}
