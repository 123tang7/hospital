#include "patientdialog.h"

#include <QComboBox>
#include <QDate>
#include <QDateEdit>
#include <QDialogButtonBox>
#include <QDoubleSpinBox>
#include <QFormLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QRegularExpression>
#include <QSpinBox>
#include <QVBoxLayout>

PatientDialog::PatientDialog(QWidget *parent)
    : QDialog(parent)
{
    setWindowTitle(QStringLiteral("患者信息"));
    setMinimumWidth(420);

    m_nameEdit = new QLineEdit(this);
    m_nameEdit->setPlaceholderText(QStringLiteral("必填，患者姓名"));

    m_genderCombo = new QComboBox(this);
    m_genderCombo->addItems({QStringLiteral("男"), QStringLiteral("女")});

    m_ageSpin = new QSpinBox(this);
    m_ageSpin->setRange(0, 150);
    m_ageSpin->setSuffix(QStringLiteral(" 岁"));

    m_idCardEdit = new QLineEdit(this);
    m_idCardEdit->setPlaceholderText(QStringLiteral("选填，18 位身份证号"));
    m_idCardEdit->setMaxLength(18);

    m_phoneEdit = new QLineEdit(this);
    m_phoneEdit->setPlaceholderText(QStringLiteral("选填，11 位手机号"));
    m_phoneEdit->setMaxLength(11);

    m_deptCombo = new QComboBox(this);
    m_doctorCombo = new QComboBox(this);
    m_diagnoseEdit = new QLineEdit(this);
    m_diagnoseEdit->setPlaceholderText(QStringLiteral("初步诊断"));

    m_dateEdit = new QDateEdit(QDate::currentDate(), this);
    m_dateEdit->setDisplayFormat(QStringLiteral("yyyy-MM-dd"));
    m_dateEdit->setCalendarPopup(true);

    m_feeSpin = new QDoubleSpinBox(this);
    m_feeSpin->setRange(0, 100000);
    m_feeSpin->setDecimals(2);
    m_feeSpin->setPrefix(QStringLiteral("¥ "));

    auto *form = new QFormLayout;
    form->setLabelAlignment(Qt::AlignRight | Qt::AlignVCenter);
    form->addRow(QStringLiteral("姓　　名"), m_nameEdit);
    form->addRow(QStringLiteral("性　　别"), m_genderCombo);
    form->addRow(QStringLiteral("年　　龄"), m_ageSpin);
    form->addRow(QStringLiteral("身份证号"), m_idCardEdit);
    form->addRow(QStringLiteral("联系电话"), m_phoneEdit);
    form->addRow(QStringLiteral("就诊科室"), m_deptCombo);
    form->addRow(QStringLiteral("接诊医生"), m_doctorCombo);
    form->addRow(QStringLiteral("初步诊断"), m_diagnoseEdit);
    form->addRow(QStringLiteral("就诊日期"), m_dateEdit);
    form->addRow(QStringLiteral("费　　用"), m_feeSpin);

    auto *tip = new QLabel(QStringLiteral("带 * 的“姓名”为必填项，身份证号与手机号填写后会做格式校验。"), this);
    tip->setWordWrap(true);
    tip->setStyleSheet(QStringLiteral("color:#7a7a7a;"));

    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    buttons->button(QDialogButtonBox::Ok)->setText(QStringLiteral("确定"));
    buttons->button(QDialogButtonBox::Cancel)->setText(QStringLiteral("取消"));
    connect(buttons, &QDialogButtonBox::accepted, this, &PatientDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &PatientDialog::reject);

    auto *layout = new QVBoxLayout(this);
    layout->addLayout(form);
    layout->addWidget(tip);
    layout->addWidget(buttons);
}

void PatientDialog::setChoices(const QStringList &depts, const QStringList &doctors)
{
    m_deptCombo->clear();
    m_deptCombo->addItems(depts);
    m_doctorCombo->clear();
    m_doctorCombo->addItems(doctors);
}

void PatientDialog::setValues(const QVariantList &values)
{
    if (values.size() < 10)
        return;
    m_nameEdit->setText(values.at(0).toString());
    m_genderCombo->setCurrentText(values.at(1).toString());
    m_ageSpin->setValue(values.at(2).toInt());
    m_idCardEdit->setText(values.at(3).toString());
    m_phoneEdit->setText(values.at(4).toString());
    const int deptPos = m_deptCombo->findText(values.at(5).toString());
    if (deptPos >= 0)
        m_deptCombo->setCurrentIndex(deptPos);
    const int doctorPos = m_doctorCombo->findText(values.at(6).toString());
    if (doctorPos >= 0)
        m_doctorCombo->setCurrentIndex(doctorPos);
    m_diagnoseEdit->setText(values.at(7).toString());
    const QDate date = QDate::fromString(values.at(8).toString(), QStringLiteral("yyyy-MM-dd"));
    if (date.isValid())
        m_dateEdit->setDate(date);
    m_feeSpin->setValue(values.at(9).toDouble());
}

QVariantList PatientDialog::values() const
{
    return {m_nameEdit->text().trimmed(),
            m_genderCombo->currentText(),
            m_ageSpin->value(),
            m_idCardEdit->text().trimmed(),
            m_phoneEdit->text().trimmed(),
            m_deptCombo->currentText(),
            m_doctorCombo->currentText(),
            m_diagnoseEdit->text().trimmed(),
            m_dateEdit->date().toString(QStringLiteral("yyyy-MM-dd")),
            m_feeSpin->value()};
}

void PatientDialog::accept()
{
    if (m_nameEdit->text().trimmed().isEmpty()) {
        QMessageBox::warning(this, QStringLiteral("数据不完整"),
                             QStringLiteral("“姓名”是必填项，请输入患者姓名。"));
        m_nameEdit->setFocus();
        return;
    }

    const QString idCard = m_idCardEdit->text().trimmed();
    if (!idCard.isEmpty()) {
        static const QRegularExpression re(QStringLiteral("^\\d{17}[\\dXx]$"));
        if (!re.match(idCard).hasMatch()) {
            QMessageBox::warning(this, QStringLiteral("格式错误"),
                                 QStringLiteral("身份证号应为 18 位，最后一位可以是数字或 X。"));
            m_idCardEdit->setFocus();
            return;
        }
    }

    const QString phone = m_phoneEdit->text().trimmed();
    if (!phone.isEmpty()) {
        static const QRegularExpression re(QStringLiteral("^1\\d{10}$"));
        if (!re.match(phone).hasMatch()) {
            QMessageBox::warning(this, QStringLiteral("格式错误"),
                                 QStringLiteral("联系电话应为 11 位手机号。"));
            m_phoneEdit->setFocus();
            return;
        }
    }

    if (m_deptCombo->currentIndex() < 0 || m_doctorCombo->currentIndex() < 0) {
        QMessageBox::warning(this, QStringLiteral("数据不完整"),
                             QStringLiteral("请先选择就诊科室与接诊医生（可在“科室管理”“医生管理”中添加）。"));
        return;
    }

    QDialog::accept();
}
