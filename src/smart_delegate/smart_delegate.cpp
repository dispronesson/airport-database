#include <QLineEdit>
#include <QSpinBox>
#include <QDoubleSpinBox>
#include <QCheckBox>
#include <QRegularExpressionValidator>
#include <QDateEdit>

#include "smart_delegate.h"
#include "smart_table_model.h"

SmartDelegate::SmartDelegate(QObject *parent)
    : QStyledItemDelegate(parent) {}

QWidget *SmartDelegate::createEditor(QWidget *parent,
                                     const QStyleOptionViewItem &option,
                                     const QModelIndex &index) const
{
    const auto *model =
        qobject_cast<const SmartTableModel*>(index.model());

    if (!model)
        return QStyledItemDelegate::createEditor(parent, option, index);

    const auto &cols = model->columns();

    if (index.column() >= cols.size())
        return QStyledItemDelegate::createEditor(parent, option, index);

    const ColumnData &col = cols[index.column()];

    if (col.type == "integer") {
        auto *editor = new QSpinBox(parent);
        editor->setRange(INT_MIN, INT_MAX);
        return editor;
    }
    else if (col.type == "bigint") {
        auto *editor = new QLineEdit(parent);
        editor->setValidator(
            new QRegularExpressionValidator(
                QRegularExpression("-?\\d{1,20}"), editor));
        return editor;
    }
    else if (col.type == "numeric") {
        auto *editor = new QDoubleSpinBox(parent);
        editor->setDecimals(col.scale >= 0 ? col.scale : 2);
        editor->setRange(-1e18, 1e18);
        return editor;
    }
    else if (col.type.startsWith("char") || col.type == "varchar") {
        auto *editor = new QLineEdit(parent);
        if (col.length > 0)
            editor->setMaxLength(col.length);
        return editor;
    } else if (col.type == "date") {
        auto editor = new QDateEdit(parent);
        editor->setCalendarPopup(true);
        editor->setDisplayFormat("yyyy-MM-dd");
        editor->setMaximumDate(QDate::currentDate());
        return editor;
    }

    return QStyledItemDelegate::createEditor(parent, option, index);
}


void SmartDelegate::setEditorData(QWidget *editor, const QModelIndex &index) const {
    QVariant value = index.model()->data(index, Qt::EditRole);

    if (auto spin = qobject_cast<QSpinBox*>(editor))
        spin->setValue(value.toInt());
    else if (auto dbl = qobject_cast<QDoubleSpinBox*>(editor))
        dbl->setValue(value.toDouble());
    else if (auto line = qobject_cast<QLineEdit*>(editor))
        line->setText(value.toString());
    else if (auto date = qobject_cast<QDateEdit*>(editor)) {
        QDate d = value.canConvert<QDate>() ? value.toDate() :
                    QDate::fromString(value.toString(), Qt::ISODate);

        if (d.isValid()) date->setDate(d);
        else date->setDate(QDate::currentDate());
    }
    else
        QStyledItemDelegate::setEditorData(editor, index);
}

void SmartDelegate::setModelData(QWidget *editor, QAbstractItemModel *model,
                                 const QModelIndex &index) const
{
    if (auto spin = qobject_cast<QSpinBox*>(editor))
        model->setData(index, spin->value(), Qt::EditRole);
    else if (auto dbl = qobject_cast<QDoubleSpinBox*>(editor))
        model->setData(index, dbl->value(), Qt::EditRole);
    else if (auto line = qobject_cast<QLineEdit*>(editor))
        model->setData(index, line->text(), Qt::EditRole);
    else if (auto date = qobject_cast<QDateEdit*>(editor)) {
        model->setData(index, 
            date->date().toString(Qt::ISODate), Qt::EditRole);
    }
    else
        QStyledItemDelegate::setModelData(editor, model, index);
}