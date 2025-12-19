#ifndef OBJECT_DIALOG_H
#define OBJECT_DIALOG_H

#include <QDialog>
#include <QRegularExpressionValidator>
#include <QStandardItem>

#include "config.h"

namespace Ui { class ObjectDialog; }

class ObjectDialog : public QDialog {
    Q_OBJECT

public:
    explicit ObjectDialog(QStandardItem *item, bool isNew = true, QWidget *parent = nullptr);
    ~ObjectDialog() override;

    void setName(const QString &name);
    QString name() const;

private:
    void initConnections();
    void updateDialog(bool isNew);
    void onTextChanged();

    Ui::ObjectDialog *ui;
    QRegularExpressionValidator *validator;

    QString objName;
    TreeNodeType nodeType;
    QString oldName; 
};

#endif // OBJECT_DIALOG_H