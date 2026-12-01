#include "comboboxdelegate.h"

#include <QComboBox>

ComboBoxDelegate::ComboBoxDelegate(QObject *parent)
    : QStyledItemDelegate(parent)
{
}

QWidget *ComboBoxDelegate::createEditor(QWidget *parent, const QStyleOptionViewItem &option,
                                        const QModelIndex &index) const
{
    Q_UNUSED(option)
    Q_UNUSED(index)
    auto *editor = new QComboBox(parent);
    editor->setFrame(false);
    editor->addItems(m_items);
    // 编辑完成（选中某一项）后立刻通知视图提交数据
    auto *self = const_cast<ComboBoxDelegate *>(this);
    connect(editor, &QComboBox::currentTextChanged, self, [self, editor](const QString &) {
        emit self->commitData(editor);
    });
    return editor;
}

void ComboBoxDelegate::setEditorData(QWidget *editor, const QModelIndex &index) const
{
    const QString value = index.model()->data(index, Qt::EditRole).toString();
    auto *combo = qobject_cast<QComboBox *>(editor);
    if (!combo)
        return;
    const int pos = combo->findText(value);
    if (pos >= 0)
        combo->setCurrentIndex(pos);
}

void ComboBoxDelegate::setModelData(QWidget *editor, QAbstractItemModel *model,
                                    const QModelIndex &index) const
{
    auto *combo = qobject_cast<QComboBox *>(editor);
    if (!combo)
        return;
    model->setData(index, combo->currentText(), Qt::EditRole);
}

void ComboBoxDelegate::updateEditorGeometry(QWidget *editor, const QStyleOptionViewItem &option,
                                            const QModelIndex &index) const
{
    Q_UNUSED(index)
    editor->setGeometry(option.rect);
}
