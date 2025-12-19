#ifndef COLUMN_DIALOG_H
#define COLUMN_DIALOG_H

#include <QDialog>
#include <QRegularExpressionValidator>
#include <QStandardItem>

#include "config.h"

namespace Ui { class ColumnDialog; }

class ColumnDialog : public QDialog {
    Q_OBJECT

public:
    explicit ColumnDialog(QStandardItem *item, bool isNew = true, QWidget *parent = nullptr);
    ~ColumnDialog() override;
    ColumnData columnData() const;
    void setColumnData(const ColumnData &data);

private:
    void initConnections();
    void initComboBoxDataType();

    void updateDialog();
    void onCurrentTextChanged(const QString &type);
    void updateActionButton();
    void onActionButtonClicked();

    Ui::ColumnDialog *ui;
    QRegularExpressionValidator *validator;

    QString objName;
    TreeNodeType nodeType;
    ColumnData data;

    bool isNew;
};

#endif // COLUMN_DIALOG_H