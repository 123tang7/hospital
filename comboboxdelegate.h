#ifndef COMBOBOXDELEGATE_H
#define COMBOBOXDELEGATE_H

#include <QStringList>
#include <QStyledItemDelegate>

// 自定义代理：把某一列的编辑框换成下拉框。
// 性别、科室、医生三列都用它，医生/科室的候选值在运行时从数据库里读出来，
// 这样新增科室后，患者表里立刻就能选到新的科室，不需要改代码。
class ComboBoxDelegate : public QStyledItemDelegate
{
    Q_OBJECT
public:
    explicit ComboBoxDelegate(QObject *parent = nullptr);

    void setItems(const QStringList &items) { m_items = items; }
    QStringList items() const { return m_items; }

    QWidget *createEditor(QWidget *parent, const QStyleOptionViewItem &option,
                          const QModelIndex &index) const override;
    void setEditorData(QWidget *editor, const QModelIndex &index) const override;
    void setModelData(QWidget *editor, QAbstractItemModel *model,
                      const QModelIndex &index) const override;
    void updateEditorGeometry(QWidget *editor, const QStyleOptionViewItem &option,
                              const QModelIndex &index) const override;

private:
    QStringList m_items;
};

#endif // COMBOBOXDELEGATE_H
