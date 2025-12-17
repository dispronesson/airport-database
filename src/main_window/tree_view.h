#ifndef TREE_VIEW_H
#define TREE_VIEW_H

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
    LazyRole 
};


#endif // TREE_VIEW_H