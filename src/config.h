#ifndef TREE_TYPES_H
#define TREE_TYPES_H

#include <Qt>
#include <QMetaType>

enum class TreeNodeType {
    Database,
    Schema,
    Table,
    Column
};

Q_DECLARE_METATYPE(TreeNodeType)

enum TreeRoles {
    NodeTypeRole = Qt::UserRole,
    ObjectNameRole,
    LazyRole,
    ColumnTypeRole,
    ColumnLengthRole,
    ColumnPrecisionRole,
    ColumnScaleRole,
    ColumnNotNullRole,
    ColumnDefaultValueRole,
    ColumnPrimaryKeyRole
};

struct ColumnData {
    QString name;
    QString type;
    int length = -1;
    int precision = -1;
    int scale = -1;
    bool notNull = false;
    bool primaryKey = false;
    QString defaultValue;
};

enum class RowState {
    Normal,
    New, 
    Modified,
    MarkedForDelete
};

#endif // TREE_TYPES_H