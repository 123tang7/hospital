#ifndef PATIENTDIALOG_H
#define PATIENTDIALOG_H

#include <QDialog>
#include <QVariantList>

class QLineEdit;
class QComboBox;
class QSpinBox;
class QDoubleSpinBox;
class QDateEdit;

// 新增 / 修改患者记录用的表单对话框。
// 字段顺序与 t_patient 表的列顺序保持一致，values() 的结果可以直接写进 QSqlRecord。
class PatientDialog : public QDialog
{
    Q_OBJECT
public:
    explicit PatientDialog(QWidget *parent = nullptr);

    void setChoices(const QStringList &depts, const QStringList &doctors);
    void setValues(const QVariantList &values);
    QVariantList values() const;

    static int indexOfId() { return 0; }   // values() 中不含 id，由调用方处理

protected:
    void accept() override;                // 校验通过才关闭

private:
    QLineEdit *m_nameEdit = nullptr;
    QComboBox *m_genderCombo = nullptr;
    QSpinBox *m_ageSpin = nullptr;
    QLineEdit *m_idCardEdit = nullptr;
    QLineEdit *m_phoneEdit = nullptr;
    QComboBox *m_deptCombo = nullptr;
    QComboBox *m_doctorCombo = nullptr;
    QLineEdit *m_diagnoseEdit = nullptr;
    QDateEdit *m_dateEdit = nullptr;
    QDoubleSpinBox *m_feeSpin = nullptr;
};

#endif // PATIENTDIALOG_H
