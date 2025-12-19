#ifndef SMART_DELEGATE_H
#define SMART_DELEGATE_H

#include <QStyledItemDelegate>

#include "../config.h"

class SmartDelegate : public QStyledItemDelegate {
    Q_OBJECT

public:
    explicit SmartDelegate(QObject *parent = nullptr);

    QWidget *createEditor(QWidget *parent,
                          const QStyleOptionViewItem &option,
                          const QModelIndex &index) const override;

    void setEditorData(QWidget *editor, const QModelIndex &index) const override;
    void setModelData(QWidget *editor, QAbstractItemModel *model,
                      const QModelIndex &index) const override;
};

#endif // SMART_DELEGATE_H