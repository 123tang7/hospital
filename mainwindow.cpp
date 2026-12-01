#include "mainwindow.h"

#include "comboboxdelegate.h"
#include "dbhelper.h"
#include "patientdialog.h"

#include <QAction>
#include <QApplication>
#include <QComboBox>
#include <QCoreApplication>
#include <QDate>
#include <QFont>
#include <QFrame>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QKeySequence>
#include <QMessageBox>
#include <QPushButton>
#include <QShortcut>
#include <QSqlError>
#include <QSqlQuery>
#include <QSqlQueryModel>
#include <QSqlRecord>
#include <QSqlTableModel>
#include <QStackedWidget>
#include <QStatusBar>
#include <QTableView>
#include <QToolBar>
#include <QVBoxLayout>

#include <algorithm>

namespace {

const char *kDeveloper = "开发者：唐婉淇　2024414290431　24软件4班";

QPushButton *makeButton(const QString &text, bool primary = false)
{
    auto *button = new QPushButton(text);
    button->setMinimumHeight(32);
    button->setCursor(Qt::PointingHandCursor);
    if (primary) {
        button->setStyleSheet(QStringLiteral(
            "QPushButton{background:#1f6fd9;color:#ffffff;border:none;border-radius:6px;"
            "padding:4px 16px;font-weight:bold;}"
            "QPushButton:hover{background:#1a5fbb;}"
            "QPushButton:pressed{background:#164f9c;}"));
    } else {
        button->setStyleSheet(QStringLiteral(
            "QPushButton{background:#ffffff;color:#243b53;border:1px solid #c9d3e0;border-radius:6px;"
            "padding:4px 14px;}"
            "QPushButton:hover{background:#f2f6fb;border-color:#8fb4e0;}"));
    }
    return button;
}

QLabel *makeSectionTitle(const QString &text)
{
    auto *label = new QLabel(text);
    label->setStyleSheet(QStringLiteral("font-size:16px;font-weight:bold;color:#1f3b73;"));
    return label;
}

} // namespace

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
{
    setWindowTitle(QStringLiteral("医院诊疗系统 - 唐婉淇 2024414290431"));
    resize(1220, 760);

    // 1. 先连数据库，界面里的模型依赖它
    QString error;
    const QString dbPath = QCoreApplication::applicationDirPath() + QStringLiteral("/hospital.db");
    m_dbReady = DbHelper::instance().open(dbPath, &error);

    // 2. 界面：登录页 + 主工作区，用 QStackedWidget 切换
    createToolBar();
    m_stack = new QStackedWidget(this);
    m_stack->addWidget(createLoginPage());
    m_stack->addWidget(createWorkPage());
    setCentralWidget(m_stack);
    m_toolBar->setVisible(false);

    // 3. 状态栏：右边常驻开发者信息与当前用户
    auto *devLabel = new QLabel(QString::fromUtf8(kDeveloper));
    devLabel->setStyleSheet(QStringLiteral("color:#52606d;"));
    m_userLabel = new QLabel(QStringLiteral("未登录"));
    m_userLabel->setStyleSheet(QStringLiteral("color:#1f6fd9;font-weight:bold;"));
    statusBar()->addPermanentWidget(devLabel);
    statusBar()->addPermanentWidget(new QLabel(QStringLiteral("　|　")));
    statusBar()->addPermanentWidget(m_userLabel);

    if (!m_dbReady) {
        // 连接失败时不允许登录，并在界面上说明原因
        m_loginButton->setEnabled(false);
        m_loginTip->setText(QStringLiteral("数据库不可用，无法登录"));
        showError(QStringLiteral("数据库连接失败"),
                  QStringLiteral("%1\n\n数据库文件：%2").arg(error, dbPath));
        statusBar()->showMessage(QStringLiteral("数据库连接失败：%1").arg(error));
    } else {
        m_userEdit->setFocus();
        refreshChoices();
        statusBar()->showMessage(
            QStringLiteral("数据库已连接：%1（默认账号 admin / 123456）").arg(dbPath));
    }
}

MainWindow::~MainWindow() = default;

// ------------------------------------------------------------------ 工具栏
void MainWindow::createToolBar()
{
    m_toolBar = addToolBar(QStringLiteral("查询与操作"));
    m_toolBar->setObjectName(QStringLiteral("mainToolBar"));
    m_toolBar->setMovable(false);
    m_toolBar->setToolButtonStyle(Qt::ToolButtonTextOnly);
    m_toolBar->setStyleSheet(QStringLiteral(
        "QToolBar{background:#f7f9fc;border-bottom:1px solid #dbe3ec;spacing:6px;padding:4px 8px;}"
        "QToolButton{padding:4px 10px;border-radius:4px;}"
        "QToolButton:hover{background:#e6eef9;}"));

    auto *fieldLabel = new QLabel(QStringLiteral(" 查询字段 "));
    m_fieldCombo = new QComboBox;
    m_fieldCombo->addItem(QStringLiteral("全部字段"), QString());
    m_fieldCombo->addItem(QStringLiteral("姓名"), QStringLiteral("name"));
    m_fieldCombo->addItem(QStringLiteral("身份证号"), QStringLiteral("id_card"));
    m_fieldCombo->addItem(QStringLiteral("联系电话"), QStringLiteral("phone"));
    m_fieldCombo->addItem(QStringLiteral("科室"), QStringLiteral("dept"));
    m_fieldCombo->addItem(QStringLiteral("医生"), QStringLiteral("doctor"));
    m_fieldCombo->addItem(QStringLiteral("诊断"), QStringLiteral("diagnose"));
    m_fieldCombo->setMinimumWidth(110);

    m_keywordEdit = new QLineEdit;
    m_keywordEdit->setPlaceholderText(QStringLiteral("输入关键字后回车查询，例如：内科 / 刘 / 1391234"));
    m_keywordEdit->setClearButtonEnabled(true);
    m_keywordEdit->setMinimumWidth(320);

    m_searchAction = m_toolBar->addAction(QStringLiteral("查询"));
    m_resetAction = m_toolBar->addAction(QStringLiteral("重置"));
    m_toolBar->addSeparator();
    m_refreshAction = m_toolBar->addAction(QStringLiteral("刷新数据"));
    m_logoutAction = m_toolBar->addAction(QStringLiteral("退出登录"));

    // 代码方式把控件塞进工具栏：先放 QAction，再把自定义控件 addWidget 进去
    m_toolBar->addWidget(fieldLabel);
    m_toolBar->addWidget(m_fieldCombo);
    m_toolBar->addWidget(m_keywordEdit);
    m_toolBar->addSeparator();
    m_toolBar->addAction(m_searchAction);
    m_toolBar->addAction(m_resetAction);
    m_toolBar->addSeparator();
    m_toolBar->addAction(m_refreshAction);
    m_toolBar->addAction(m_logoutAction);

    connect(m_searchAction, &QAction::triggered, this, &MainWindow::onSearch);
    connect(m_resetAction, &QAction::triggered, this, &MainWindow::onResetSearch);
    connect(m_refreshAction, &QAction::triggered, this, &MainWindow::onRefreshAll);
    connect(m_logoutAction, &QAction::triggered, this, &MainWindow::doLogout);
    connect(m_keywordEdit, &QLineEdit::returnPressed, this, &MainWindow::onSearch);

    // 快捷键：刷新、退出登录（Ctrl+F 留给“聚焦查询框”，见 createWorkPage）
    m_resetAction->setShortcut(QKeySequence(QStringLiteral("Ctrl+R")));
    m_refreshAction->setShortcut(QKeySequence(QStringLiteral("F5")));
    m_logoutAction->setShortcut(QKeySequence(QStringLiteral("Ctrl+L")));
}

// 键盘快捷键：全部功能都能用键盘完成，鼠标只是辅助
void MainWindow::focusSearch()
{
    m_keywordEdit->setFocus();
    m_keywordEdit->selectAll();
}

// ------------------------------------------------------------------ 登录页
QWidget *MainWindow::createLoginPage()
{
    auto *page = new QWidget;
    page->setObjectName(QStringLiteral("loginPage"));
    page->setStyleSheet(QStringLiteral(
        "QWidget#loginPage{background:qlineargradient(x1:0,y1:0,x2:1,y2:1,"
        "stop:0 #eef4fb,stop:1 #dce7f4);}"));

    auto *card = new QFrame;
    card->setObjectName(QStringLiteral("loginCard"));
    card->setFixedWidth(420);
    card->setStyleSheet(QStringLiteral(
        "QFrame#loginCard{background:#ffffff;border:1px solid #d5dde8;border-radius:12px;}"));

    auto *title = new QLabel(QStringLiteral("医院诊疗系统"));
    title->setAlignment(Qt::AlignCenter);
    title->setStyleSheet(QStringLiteral("font-size:24px;font-weight:bold;color:#1f3b73;"));

    auto *subtitle = new QLabel(QStringLiteral("Hospital Registration & Patient Management"));
    subtitle->setAlignment(Qt::AlignCenter);
    subtitle->setStyleSheet(QStringLiteral("color:#8a97a6;font-size:11px;"));

    m_userEdit = new QLineEdit;
    m_userEdit->setPlaceholderText(QStringLiteral("用户名，例如 admin"));
    m_pwdEdit = new QLineEdit;
    m_pwdEdit->setPlaceholderText(QStringLiteral("密码，例如 123456"));
    m_pwdEdit->setEchoMode(QLineEdit::Password);
    for (QLineEdit *edit : {m_userEdit, m_pwdEdit}) {
        edit->setMinimumHeight(36);
        edit->setStyleSheet(QStringLiteral(
            "QLineEdit{border:1px solid #c9d3e0;border-radius:6px;padding:0 10px;background:#fbfcfe;}"
            "QLineEdit:focus{border-color:#1f6fd9;background:#ffffff;}"));
    }

    m_loginButton = new QPushButton(QStringLiteral("登 录"));
    m_loginButton->setMinimumHeight(38);
    m_loginButton->setCursor(Qt::PointingHandCursor);
    m_loginButton->setDefault(true);
    m_loginButton->setStyleSheet(QStringLiteral(
        "QPushButton{background:#1f6fd9;color:#fff;border:none;border-radius:6px;"
        "font-size:15px;font-weight:bold;}"
        "QPushButton:hover{background:#1a5fbb;}"
        "QPushButton:disabled{background:#a9bdd6;}"));

    m_loginTip = new QLabel;
    m_loginTip->setAlignment(Qt::AlignCenter);
    m_loginTip->setStyleSheet(QStringLiteral("color:#c0392b;min-height:18px;"));

    auto *info = new QLabel(QStringLiteral("默认账号：admin / 123456　zhangys / 123456"));
    info->setAlignment(Qt::AlignCenter);
    info->setStyleSheet(QStringLiteral("color:#8a97a6;font-size:11px;"));

    auto *dev = new QLabel(QString::fromUtf8(kDeveloper));
    dev->setAlignment(Qt::AlignCenter);
    dev->setStyleSheet(QStringLiteral("color:#52606d;font-size:11px;"));

    auto *cardLayout = new QVBoxLayout(card);
    cardLayout->setContentsMargins(28, 26, 28, 22);
    cardLayout->setSpacing(10);
    cardLayout->addWidget(title);
    cardLayout->addWidget(subtitle);
    cardLayout->addSpacing(12);
    cardLayout->addWidget(m_userEdit);
    cardLayout->addWidget(m_pwdEdit);
    cardLayout->addWidget(m_loginButton);
    cardLayout->addWidget(m_loginTip);
    cardLayout->addWidget(info);
    cardLayout->addSpacing(6);
    cardLayout->addWidget(dev);

    auto *layout = new QVBoxLayout(page);
    layout->addStretch(1);
    auto *row = new QHBoxLayout;
    row->addStretch(1);
    row->addWidget(card);
    row->addStretch(1);
    layout->addLayout(row);
    layout->addStretch(1);

    connect(m_loginButton, &QPushButton::clicked, this, &MainWindow::doLogin);
    connect(m_pwdEdit, &QLineEdit::returnPressed, this, &MainWindow::doLogin);
    connect(m_userEdit, &QLineEdit::returnPressed, this, &MainWindow::doLogin);
    return page;
}

// ------------------------------------------------------------------ 工作区
QWidget *MainWindow::createWorkPage()
{
    auto *page = new QWidget;

    // 左侧导航
    auto *side = new QFrame;
    side->setFixedWidth(196);
    side->setStyleSheet(QStringLiteral("QFrame{background:#22384f;}"));
    auto *sideLayout = new QVBoxLayout(side);
    sideLayout->setContentsMargins(0, 16, 0, 12);
    sideLayout->setSpacing(6);

    auto *brand = new QLabel(QStringLiteral("医院诊疗系统"));
    brand->setAlignment(Qt::AlignCenter);
    brand->setStyleSheet(QStringLiteral("color:#ffffff;font-size:16px;font-weight:bold;"));
    auto *brandSub = new QLabel(QStringLiteral("HIS · 门诊工作台"));
    brandSub->setAlignment(Qt::AlignCenter);
    brandSub->setStyleSheet(QStringLiteral("color:#8fa6bd;font-size:11px;"));
    sideLayout->addWidget(brand);
    sideLayout->addWidget(brandSub);
    sideLayout->addSpacing(14);

    m_nav = new QListWidget;
    m_nav->addItems({QStringLiteral("患者信息管理"), QStringLiteral("医生信息管理"),
                     QStringLiteral("科室信息管理"), QStringLiteral("操作日志")});
    m_nav->setStyleSheet(QStringLiteral(
        "QListWidget{background:transparent;border:none;color:#c9d6e3;font-size:13px;}"
        "QListWidget::item{height:40px;padding-left:18px;border-left:3px solid transparent;}"
        "QListWidget::item:hover{background:#2b465f;color:#ffffff;}"
        "QListWidget::item:selected{background:#1f6fd9;color:#ffffff;border-left:3px solid #7fc4ff;}"));
    sideLayout->addWidget(m_nav);
    sideLayout->addStretch(1);

    auto *sideDev = new QLabel(QStringLiteral("唐婉淇　2024414290431\n24 软件 4 班"));
    sideDev->setAlignment(Qt::AlignCenter);
    sideDev->setStyleSheet(QStringLiteral("color:#8fa6bd;font-size:11px;"));
    sideLayout->addWidget(sideDev);

    // 右侧：标题栏 + 内容堆栈
    auto *right = new QWidget;
    auto *rightLayout = new QVBoxLayout(right);
    rightLayout->setContentsMargins(0, 0, 0, 0);
    rightLayout->setSpacing(0);

    auto *header = new QFrame;
    header->setFixedHeight(52);
    header->setStyleSheet(QStringLiteral(
        "QFrame{background:#ffffff;border-bottom:1px solid #e3e9f1;}"));
    auto *headerLayout = new QHBoxLayout(header);
    headerLayout->setContentsMargins(16, 0, 16, 0);
    m_pageTitle = makeSectionTitle(QStringLiteral("患者信息管理"));
    headerLayout->addWidget(m_pageTitle);
    headerLayout->addStretch(1);
    auto *who = new QLabel(QStringLiteral("唐婉淇 · 2024414290431"));
    who->setStyleSheet(QStringLiteral("color:#52606d;"));
    headerLayout->addWidget(who);

    m_content = new QStackedWidget;
    m_content->addWidget(createPatientPage());
    m_content->addWidget(createDoctorPage());
    m_content->addWidget(createDeptPage());
    m_content->addWidget(createLogPage());

    rightLayout->addWidget(header);
    rightLayout->addWidget(m_content, 1);

    auto *layout = new QHBoxLayout(page);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);
    layout->addWidget(side);
    layout->addWidget(right, 1);

    connect(m_nav, &QListWidget::currentRowChanged, this, &MainWindow::onNavChanged);
    m_nav->setCurrentRow(0);

    // 功能快捷键（便于纯键盘操作，也方便录制演示视频）
    auto addShortcut = [this](const QString &key, void (MainWindow::*slot)()) {
        auto *shortcut = new QShortcut(QKeySequence(key), this);
        connect(shortcut, &QShortcut::activated, this, slot);
    };
    addShortcut(QStringLiteral("Ctrl+N"), &MainWindow::addPatient);
    addShortcut(QStringLiteral("Ctrl+F"), &MainWindow::focusSearch);
    addShortcut(QStringLiteral("Ctrl+S"), &MainWindow::savePatientChanges);
    addShortcut(QStringLiteral("Ctrl+Delete"), &MainWindow::removePatient);
    addShortcut(QStringLiteral("Ctrl+Shift+Z"), &MainWindow::revertPatientChanges);

    // Ctrl+1~4 切换左侧导航页面
    for (int i = 0; i < 4; ++i) {
        auto *shortcut = new QShortcut(QKeySequence(QStringLiteral("Ctrl+%1").arg(i + 1)), this);
        connect(shortcut, &QShortcut::activated, this, [this, i] {
            if (m_nav && m_stack->currentIndex() == 1)
                m_nav->setCurrentRow(i);
        });
    }
    return page;
}

QWidget *MainWindow::createPatientPage()
{
    auto *page = new QWidget;
    auto *layout = new QVBoxLayout(page);
    layout->setContentsMargins(14, 12, 14, 12);
    layout->setSpacing(8);

    auto *bar = new QHBoxLayout;
    auto *addBtn = makeButton(QStringLiteral("新增患者"), true);
    auto *delBtn = makeButton(QStringLiteral("删除选中"));
    auto *saveBtn = makeButton(QStringLiteral("保存修改"));
    auto *revertBtn = makeButton(QStringLiteral("撤销修改"));
    m_patientHint = new QLabel;
    m_patientHint->setStyleSheet(QStringLiteral("color:#52606d;"));
    bar->addWidget(addBtn);
    bar->addWidget(delBtn);
    bar->addWidget(saveBtn);
    bar->addWidget(revertBtn);
    bar->addSpacing(8);
    bar->addWidget(m_patientHint, 1);
    layout->addLayout(bar);

    m_patientView = new QTableView;
    m_patientView->setStyleSheet(QStringLiteral(
        "QTableView{background:#ffffff;border:1px solid #dbe3ec;border-radius:6px;"
        "gridline-color:#eef2f7;selection-background-color:#d6e8ff;selection-color:#10314f;}"
        "QHeaderView::section{background:#f2f6fb;border:none;border-right:1px solid #e3e9f1;"
        "border-bottom:1px solid #dbe3ec;padding:5px;color:#243b53;font-weight:bold;}"));
    m_patientView->setAlternatingRowColors(true);
    m_patientView->verticalHeader()->setVisible(false);
    m_patientView->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_patientView->setEditTriggers(QAbstractItemView::DoubleClicked
                                   | QAbstractItemView::SelectedClicked
                                   | QAbstractItemView::EditKeyPressed);
    layout->addWidget(m_patientView, 1);

    preparePatientModel();
    m_patientView->setModel(m_patientModel);
    if (m_patientModel) {
        QFont tableFont = m_patientView->font();
        tableFont.setPointSize(9);
        m_patientView->setFont(tableFont);
        m_patientView->setColumnHidden(0, true);   // 编号是内部主键，列表里不必显示
        m_patientView->setColumnWidth(1, 85);
        m_patientView->setColumnWidth(2, 52);
        m_patientView->setColumnWidth(3, 52);
        m_patientView->setColumnWidth(4, 138);
        m_patientView->setColumnWidth(5, 110);
        m_patientView->setColumnWidth(6, 70);
        m_patientView->setColumnWidth(7, 80);
        m_patientView->setColumnWidth(9, 96);
        m_patientView->setColumnWidth(10, 72);
        m_patientView->horizontalHeader()->setSectionResizeMode(8, QHeaderView::Stretch);
    }

    connect(addBtn, &QPushButton::clicked, this, &MainWindow::addPatient);
    connect(delBtn, &QPushButton::clicked, this, &MainWindow::removePatient);
    connect(saveBtn, &QPushButton::clicked, this, &MainWindow::savePatientChanges);
    connect(revertBtn, &QPushButton::clicked, this, &MainWindow::revertPatientChanges);
    return page;
}

QWidget *MainWindow::createDoctorPage()
{
    auto *page = new QWidget;
    auto *layout = new QVBoxLayout(page);
    layout->setContentsMargins(14, 12, 14, 12);
    layout->setSpacing(8);

    auto *bar = new QHBoxLayout;
    auto *addBtn = makeButton(QStringLiteral("新增医生"), true);
    auto *delBtn = makeButton(QStringLiteral("删除选中"));
    auto *saveBtn = makeButton(QStringLiteral("保存修改"));
    auto *revertBtn = makeButton(QStringLiteral("撤销修改"));
    auto *hint = new QLabel(QStringLiteral("双击单元格修改，科室列可下拉选择；改完点“保存修改”写回数据库。"));
    hint->setStyleSheet(QStringLiteral("color:#52606d;"));
    bar->addWidget(addBtn);
    bar->addWidget(delBtn);
    bar->addWidget(saveBtn);
    bar->addWidget(revertBtn);
    bar->addSpacing(8);
    bar->addWidget(hint, 1);
    layout->addLayout(bar);

    m_doctorView = new QTableView;
    m_doctorView->setStyleSheet(m_patientView->styleSheet());
    m_doctorView->setAlternatingRowColors(true);
    m_doctorView->verticalHeader()->setVisible(false);
    m_doctorView->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_doctorView->setEditTriggers(QAbstractItemView::DoubleClicked
                                  | QAbstractItemView::SelectedClicked
                                  | QAbstractItemView::EditKeyPressed);
    layout->addWidget(m_doctorView, 1);

    prepareDoctorModel();
    m_doctorView->setModel(m_doctorModel);
    if (m_doctorModel)
        m_doctorView->horizontalHeader()->setStretchLastSection(true);

    connect(addBtn, &QPushButton::clicked, this, &MainWindow::addDoctorRow);
    connect(delBtn, &QPushButton::clicked, this, &MainWindow::removeDoctorRow);
    connect(saveBtn, &QPushButton::clicked, this, &MainWindow::saveDoctorChanges);
    connect(revertBtn, &QPushButton::clicked, this, &MainWindow::revertDoctorChanges);
    return page;
}

QWidget *MainWindow::createDeptPage()
{
    auto *page = new QWidget;
    auto *layout = new QVBoxLayout(page);
    layout->setContentsMargins(14, 12, 14, 12);
    layout->setSpacing(8);

    auto *bar = new QHBoxLayout;
    auto *addBtn = makeButton(QStringLiteral("新增科室"), true);
    auto *delBtn = makeButton(QStringLiteral("删除选中"));
    auto *saveBtn = makeButton(QStringLiteral("保存修改"));
    auto *revertBtn = makeButton(QStringLiteral("撤销修改"));
    auto *hint = new QLabel(QStringLiteral("科室名称有唯一约束，新增后患者表单的科室下拉框会立即更新。"));
    hint->setStyleSheet(QStringLiteral("color:#52606d;"));
    bar->addWidget(addBtn);
    bar->addWidget(delBtn);
    bar->addWidget(saveBtn);
    bar->addWidget(revertBtn);
    bar->addSpacing(8);
    bar->addWidget(hint, 1);
    layout->addLayout(bar);

    m_deptView = new QTableView;
    m_deptView->setStyleSheet(m_patientView->styleSheet());
    m_deptView->setAlternatingRowColors(true);
    m_deptView->verticalHeader()->setVisible(false);
    m_deptView->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_deptView->setEditTriggers(QAbstractItemView::DoubleClicked
                                | QAbstractItemView::SelectedClicked
                                | QAbstractItemView::EditKeyPressed);
    layout->addWidget(m_deptView, 1);

    prepareDeptModel();
    m_deptView->setModel(m_deptModel);
    if (m_deptModel)
        m_deptView->horizontalHeader()->setStretchLastSection(true);

    connect(addBtn, &QPushButton::clicked, this, &MainWindow::addDeptRow);
    connect(delBtn, &QPushButton::clicked, this, &MainWindow::removeDeptRow);
    connect(saveBtn, &QPushButton::clicked, this, &MainWindow::saveDeptChanges);
    connect(revertBtn, &QPushButton::clicked, this, &MainWindow::revertDeptChanges);
    return page;
}

QWidget *MainWindow::createLogPage()
{
    auto *page = new QWidget;
    auto *layout = new QVBoxLayout(page);
    layout->setContentsMargins(14, 12, 14, 12);
    layout->setSpacing(8);

    auto *bar = new QHBoxLayout;
    auto *refreshBtn = makeButton(QStringLiteral("刷新日志"), true);
    auto *clearBtn = makeButton(QStringLiteral("清空日志"));
    auto *hint = new QLabel(QStringLiteral("记录登录、增删改等关键操作，用于事后核对数据变化。"));
    hint->setStyleSheet(QStringLiteral("color:#52606d;"));
    bar->addWidget(refreshBtn);
    bar->addWidget(clearBtn);
    bar->addSpacing(8);
    bar->addWidget(hint, 1);
    layout->addLayout(bar);

    m_logView = new QTableView;
    m_logView->setStyleSheet(m_patientView->styleSheet());
    m_logView->setAlternatingRowColors(true);
    m_logView->verticalHeader()->setVisible(false);
    m_logView->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_logView->setEditTriggers(QAbstractItemView::NoEditTriggers);
    layout->addWidget(m_logView, 1);

    prepareLogModel();
    m_logView->setModel(m_logModel);
    if (m_logModel) {
        // 详情列自适应剩余宽度，其余列按内容给固定宽度，避免时间列过宽、详情被截断
        m_logView->horizontalHeader()->setStretchLastSection(false);
        m_logView->setColumnWidth(0, 70);
        m_logView->setColumnWidth(1, 100);
        m_logView->setColumnWidth(2, 120);
        m_logView->setColumnWidth(4, 190);
        m_logView->horizontalHeader()->setSectionResizeMode(3, QHeaderView::Stretch);
    }

    connect(refreshBtn, &QPushButton::clicked, this, &MainWindow::refreshLog);
    connect(clearBtn, &QPushButton::clicked, this, &MainWindow::clearLog);
    return page;
}

// ------------------------------------------------------------------ 模型
void MainWindow::preparePatientModel()
{
    if (!m_dbReady)
        return;
    m_patientModel = new QSqlTableModel(this, DbHelper::instance().db());
    m_patientModel->setTable(QStringLiteral("t_patient"));
    m_patientModel->setEditStrategy(QSqlTableModel::OnManualSubmit);

    const QStringList headers = {QStringLiteral("编号"), QStringLiteral("姓名"),
                                 QStringLiteral("性别"), QStringLiteral("年龄"),
                                 QStringLiteral("身份证号"), QStringLiteral("联系电话"),
                                 QStringLiteral("科室"), QStringLiteral("医生"),
                                 QStringLiteral("初步诊断"), QStringLiteral("就诊日期"),
                                 QStringLiteral("费用")};
    for (int i = 0; i < headers.size(); ++i)
        m_patientModel->setHeaderData(i, Qt::Horizontal, headers.at(i));

    if (!m_patientModel->select()) {
        showError(QStringLiteral("加载患者数据失败"), m_patientModel->lastError().text());
        return;
    }

    auto *gender = new ComboBoxDelegate(this);
    gender->setItems({QStringLiteral("男"), QStringLiteral("女")});
    m_patientView->setItemDelegateForColumn(2, gender);

    auto *deptDelegate = new ComboBoxDelegate(this);
    deptDelegate->setItems(DbHelper::instance().distinctValues(QStringLiteral("t_department"),
                                                               QStringLiteral("name")));
    m_patientView->setItemDelegateForColumn(6, deptDelegate);

    auto *doctorDelegate = new ComboBoxDelegate(this);
    doctorDelegate->setItems(DbHelper::instance().distinctValues(QStringLiteral("t_doctor"),
                                                                QStringLiteral("name")));
    m_patientView->setItemDelegateForColumn(7, doctorDelegate);

    updateStatusBar();
}

void MainWindow::prepareDoctorModel()
{
    if (!m_dbReady)
        return;
    m_doctorModel = new QSqlTableModel(this, DbHelper::instance().db());
    m_doctorModel->setTable(QStringLiteral("t_doctor"));
    m_doctorModel->setEditStrategy(QSqlTableModel::OnManualSubmit);
    const QStringList headers = {QStringLiteral("编号"), QStringLiteral("姓名"),
                                 QStringLiteral("职称"), QStringLiteral("科室"),
                                 QStringLiteral("联系电话"), QStringLiteral("挂号费")};
    for (int i = 0; i < headers.size(); ++i)
        m_doctorModel->setHeaderData(i, Qt::Horizontal, headers.at(i));
    if (!m_doctorModel->select())
        showError(QStringLiteral("加载医生数据失败"), m_doctorModel->lastError().text());

    auto *deptDelegate = new ComboBoxDelegate(this);
    deptDelegate->setItems(DbHelper::instance().distinctValues(QStringLiteral("t_department"),
                                                               QStringLiteral("name")));
    m_doctorView->setItemDelegateForColumn(3, deptDelegate);
}

void MainWindow::prepareDeptModel()
{
    if (!m_dbReady)
        return;
    m_deptModel = new QSqlTableModel(this, DbHelper::instance().db());
    m_deptModel->setTable(QStringLiteral("t_department"));
    m_deptModel->setEditStrategy(QSqlTableModel::OnManualSubmit);
    const QStringList headers = {QStringLiteral("编号"), QStringLiteral("科室名称"),
                                 QStringLiteral("位置"), QStringLiteral("联系电话")};
    for (int i = 0; i < headers.size(); ++i)
        m_deptModel->setHeaderData(i, Qt::Horizontal, headers.at(i));
    if (!m_deptModel->select())
        showError(QStringLiteral("加载科室数据失败"), m_deptModel->lastError().text());
}

void MainWindow::prepareLogModel()
{
    if (!m_dbReady)
        return;
    m_logModel = new QSqlQueryModel(this);
    m_logModel->setQuery(QStringLiteral(
        "SELECT id AS 编号, username AS 用户, action AS 操作, detail AS 详情, log_time AS 时间 "
        "FROM t_log ORDER BY id DESC LIMIT 200"), DbHelper::instance().db());
    if (m_logModel->lastError().isValid())
        showError(QStringLiteral("加载日志失败"), m_logModel->lastError().text());
}

// ------------------------------------------------------------------ 登录
bool MainWindow::checkLogin(const QString &user, const QString &pwd)
{
    QSqlQuery query(DbHelper::instance().db());
    query.prepare(QStringLiteral(
        "SELECT real_name, role FROM t_user WHERE username = ? AND password = ?"));
    query.addBindValue(user);
    query.addBindValue(pwd);
    if (!query.exec()) {
        showError(QStringLiteral("查询失败"), query.lastError().text());
        return false;
    }
    if (!query.next())
        return false;

    m_realName = query.value(0).toString();
    m_role = query.value(1).toString();
    return true;
}

void MainWindow::doLogin()
{
    if (!m_dbReady) {
        QMessageBox::critical(this, QStringLiteral("无法登录"),
                              QStringLiteral("数据库未连接，请先检查数据库文件与驱动。"));
        return;
    }

    const QString user = m_userEdit->text().trimmed();
    const QString pwd = m_pwdEdit->text();
    if (user.isEmpty() || pwd.isEmpty()) {
        m_loginTip->setText(QStringLiteral("请输入用户名和密码"));
        return;
    }

    if (!checkLogin(user, pwd)) {
        m_loginTip->setText(QStringLiteral("用户名或密码错误"));
        DbHelper::instance().log(user, QStringLiteral("登录失败"), QStringLiteral("密码错误"));
        m_pwdEdit->clear();
        m_pwdEdit->setFocus();
        return;
    }

    m_user = user;
    m_loginTip->clear();
    DbHelper::instance().log(user, QStringLiteral("登录成功"),
                             QStringLiteral("%1（%2）进入系统").arg(m_realName, m_role));
    enterWorkPage();
}

void MainWindow::enterWorkPage()
{
    m_stack->setCurrentIndex(1);
    m_toolBar->setVisible(true);
    m_nav->setCurrentRow(0);
    m_userLabel->setText(QStringLiteral("%1（%2）").arg(m_realName, m_role));
    refreshChoices();
    refreshLog();
    updateStatusBar();
    statusBar()->showMessage(
        QStringLiteral("欢迎回来，%1！当前共 %2 位患者记录。")
            .arg(m_realName)
            .arg(m_patientModel ? m_patientModel->rowCount() : 0),
        5000);
}

void MainWindow::doLogout()
{
    if (m_patientModel && !askSubmitPending(m_patientModel, QStringLiteral("患者信息")))
        return;
    if (m_doctorModel && !askSubmitPending(m_doctorModel, QStringLiteral("医生信息")))
        return;
    if (m_deptModel && !askSubmitPending(m_deptModel, QStringLiteral("科室信息")))
        return;

    if (!m_user.isEmpty())
        DbHelper::instance().log(m_user, QStringLiteral("退出登录"),
                                 QStringLiteral("%1 退出系统").arg(m_realName));
    m_user.clear();
    m_realName.clear();
    m_role.clear();
    m_userLabel->setText(QStringLiteral("未登录"));
    m_toolBar->setVisible(false);
    m_pwdEdit->clear();
    m_stack->setCurrentIndex(0);
    m_userEdit->setFocus();
    statusBar()->showMessage(QStringLiteral("已退出登录"), 3000);
}

void MainWindow::onNavChanged(int row)
{
    if (row < 0 || !m_content)
        return;
    m_content->setCurrentIndex(row);
    const QStringList titles = {QStringLiteral("患者信息管理"), QStringLiteral("医生信息管理"),
                                QStringLiteral("科室信息管理"), QStringLiteral("操作日志")};
    if (row < titles.size())
        m_pageTitle->setText(titles.at(row));
    if (row == 3)
        refreshLog();
}

// ------------------------------------------------------------------ 查询
void MainWindow::onSearch()
{
    if (!m_patientModel)
        return;
    if (!askSubmitPending(m_patientModel, QStringLiteral("患者信息")))
        return;

    const QString keyword = m_keywordEdit->text().trimmed();
    if (keyword.isEmpty()) {
        m_patientModel->setFilter(QString());
        m_patientModel->select();
        updateStatusBar();
        return;
    }

    QString escaped = keyword;
    escaped.replace(QLatin1Char('\''), QStringLiteral("''"));
    const QString like = QStringLiteral(" LIKE '%%1%'").arg(escaped);

    const QString field = m_fieldCombo->currentData().toString();
    QString filter;
    if (field.isEmpty()) {
        QStringList conditions;
        for (const QString &column : {QStringLiteral("name"), QStringLiteral("id_card"),
                                      QStringLiteral("phone"), QStringLiteral("dept"),
                                      QStringLiteral("doctor"), QStringLiteral("diagnose")})
            conditions << column + like;
        filter = conditions.join(QStringLiteral(" OR "));
    } else {
        filter = field + like;
    }

    m_patientModel->setFilter(filter);
    if (!m_patientModel->select()) {
        showError(QStringLiteral("查询失败"), m_patientModel->lastError().text());
        return;
    }

    if (m_patientModel->rowCount() == 0) {
        // 查询无结果：列表清空，同时在提示区与状态栏说明，而不是“什么都没发生”
        m_patientHint->setText(QStringLiteral("未找到匹配“%1”的记录").arg(keyword));
        statusBar()->showMessage(QStringLiteral("查询无结果：未找到与“%1”匹配的记录").arg(keyword), 5000);
    } else {
        updateStatusBar();
        statusBar()->showMessage(
            QStringLiteral("查询到 %1 条记录").arg(m_patientModel->rowCount()), 4000);
    }
    DbHelper::instance().log(m_user, QStringLiteral("查询"),
                             QStringLiteral("关键字：%1").arg(keyword));
}

void MainWindow::onResetSearch()
{
    m_keywordEdit->clear();
    m_fieldCombo->setCurrentIndex(0);
    if (!m_patientModel)
        return;
    if (!askSubmitPending(m_patientModel, QStringLiteral("患者信息")))
        return;
    m_patientModel->setFilter(QString());
    m_patientModel->select();
    updateStatusBar();
    statusBar()->showMessage(QStringLiteral("已重置查询条件"), 3000);
}

void MainWindow::onRefreshAll()
{
    if (!askSubmitPending(m_patientModel, QStringLiteral("患者信息")))
        return;
    if (!askSubmitPending(m_doctorModel, QStringLiteral("医生信息")))
        return;
    if (!askSubmitPending(m_deptModel, QStringLiteral("科室信息")))
        return;

    if (m_patientModel)
        m_patientModel->select();
    if (m_doctorModel)
        m_doctorModel->select();
    if (m_deptModel)
        m_deptModel->select();
    refreshChoices();
    refreshLog();
    updateStatusBar();
    statusBar()->showMessage(QStringLiteral("已从数据库重新加载全部数据"), 3000);
}

// ------------------------------------------------------------------ 患者增删改
void MainWindow::addPatient()
{
    if (!m_patientModel || m_stack->currentIndex() != 1)
        return;

    PatientDialog dialog(this);
    dialog.setChoices(DbHelper::instance().distinctValues(QStringLiteral("t_department"),
                                                          QStringLiteral("name")),
                      DbHelper::instance().distinctValues(QStringLiteral("t_doctor"),
                                                          QStringLiteral("name")));
    if (dialog.exec() != QDialog::Accepted)
        return;

    QSqlRecord record = m_patientModel->record();
    const QVariantList values = dialog.values();
    const QStringList fields = {QStringLiteral("name"), QStringLiteral("gender"),
                                QStringLiteral("age"), QStringLiteral("id_card"),
                                QStringLiteral("phone"), QStringLiteral("dept"),
                                QStringLiteral("doctor"), QStringLiteral("diagnose"),
                                QStringLiteral("visit_date"), QStringLiteral("fee")};
    for (int i = 0; i < fields.size(); ++i)
        record.setValue(fields.at(i), values.at(i));

    if (!m_patientModel->insertRecord(-1, record)) {
        showError(QStringLiteral("新增失败"), m_patientModel->lastError().text());
        return;
    }
    if (!m_patientModel->submitAll()) {
        showError(QStringLiteral("写入数据库失败"), m_patientModel->lastError().text());
        m_patientModel->revertAll();
        return;
    }

    // 清掉查询条件再刷新：否则新记录会被过滤条件挡在列表外，看起来像“没写进去”
    if (!m_patientModel->filter().isEmpty()) {
        m_keywordEdit->clear();
        m_fieldCombo->setCurrentIndex(0);
        m_patientModel->setFilter(QString());
    }
    m_patientModel->select();
    updateStatusBar();

    const QString name = values.at(0).toString();
    DbHelper::instance().log(m_user, QStringLiteral("新增患者"),
                             QStringLiteral("姓名：%1，科室：%2")
                                 .arg(name, values.at(5).toString()));
    refreshLog();
    statusBar()->showMessage(QStringLiteral("已新增患者“%1”，列表已刷新").arg(name), 4000);
}

void MainWindow::removePatient()
{
    if (!m_patientModel || !m_patientView || m_stack->currentIndex() != 1)
        return;

    QModelIndexList selected = m_patientView->selectionModel()->selectedRows();
    if (selected.isEmpty()) {
        // 键盘上下键移动时只会改变 currentIndex，selectedRows() 可能为空，这里做一次兜底
        const QModelIndex current = m_patientView->currentIndex();
        if (current.isValid())
            selected << current.sibling(current.row(), 0);
    }
    if (selected.isEmpty()) {
        QMessageBox::information(this, QStringLiteral("未选择记录"),
                                 QStringLiteral("请先在表格中选中要删除的行（可按住 Ctrl 多选）。"));
        return;
    }

    QStringList names;
    for (const QModelIndex &index : selected)
        names << m_patientModel->record(index.row()).value(QStringLiteral("name")).toString();

    if (QMessageBox::question(this, QStringLiteral("确认删除"),
                              QStringLiteral("确定要删除以下 %1 条患者记录吗？\n\n%2\n\n删除后不可恢复。")
                                  .arg(names.size())
                                  .arg(names.join(QStringLiteral("、"))),
                              QMessageBox::Yes | QMessageBox::No, QMessageBox::No)
        != QMessageBox::Yes) {
        return;
    }

    // 从后往前删，避免删除一行后后面行号整体前移
    std::sort(selected.begin(), selected.end(),
              [](const QModelIndex &a, const QModelIndex &b) { return a.row() > b.row(); });
    for (const QModelIndex &index : selected)
        m_patientModel->removeRow(index.row());

    if (!m_patientModel->submitAll()) {
        showError(QStringLiteral("删除失败"), m_patientModel->lastError().text());
        m_patientModel->revertAll();
        return;
    }
    m_patientModel->select();
    updateStatusBar();
    DbHelper::instance().log(m_user, QStringLiteral("删除患者"),
                             QStringLiteral("共 %1 条：%2")
                                 .arg(names.size())
                                 .arg(names.join(QStringLiteral("、"))));
    refreshLog();
    statusBar()->showMessage(QStringLiteral("已删除 %1 条记录").arg(names.size()), 4000);
}

void MainWindow::savePatientChanges()
{
    if (!m_patientModel || m_stack->currentIndex() != 1)
        return;
    if (!m_patientModel->isDirty()) {
        statusBar()->showMessage(QStringLiteral("没有需要保存的修改"), 3000);
        return;
    }

    // 提交前校验：姓名不能为空、年龄必须是 0~150 的整数
    for (int row = 0; row < m_patientModel->rowCount(); ++row) {
        const QSqlRecord record = m_patientModel->record(row);
        const QString name = record.value(QStringLiteral("name")).toString().trimmed();
        if (name.isEmpty()) {
            QMessageBox::warning(this, QStringLiteral("数据校验未通过"),
                                 QStringLiteral("第 %1 行的“姓名”为空，请补全后再保存。").arg(row + 1));
            m_patientView->selectRow(row);
            return;
        }
        bool ok = false;
        const int age = record.value(QStringLiteral("age")).toString().toInt(&ok);
        if (!ok || age < 0 || age > 150) {
            QMessageBox::warning(this, QStringLiteral("数据校验未通过"),
                                 QStringLiteral("第 %1 行的“年龄”不是 0~150 的整数。").arg(row + 1));
            m_patientView->selectRow(row);
            return;
        }
    }

    if (!m_patientModel->submitAll()) {
        showError(QStringLiteral("保存失败"), m_patientModel->lastError().text());
        return;
    }
    m_patientModel->select();
    updateStatusBar();
    DbHelper::instance().log(m_user, QStringLiteral("修改患者"),
                             QStringLiteral("保存表格中的修改"));
    refreshLog();
    statusBar()->showMessage(QStringLiteral("修改已保存到数据库"), 4000);
}

void MainWindow::revertPatientChanges()
{
    if (!m_patientModel)
        return;
    m_patientModel->revertAll();
    m_patientModel->select();
    updateStatusBar();
    statusBar()->showMessage(QStringLiteral("已撤销未保存的修改"), 3000);
}

// ------------------------------------------------------------------ 医生
void MainWindow::addDoctorRow()
{
    if (!m_doctorModel)
        return;
    const int row = m_doctorModel->rowCount();
    m_doctorModel->insertRow(row);
    m_doctorModel->setData(m_doctorModel->index(row, 2), QStringLiteral("医师"));
    m_doctorModel->setData(m_doctorModel->index(row, 5), 10.0);
    m_doctorView->selectRow(row);
    m_doctorView->edit(m_doctorModel->index(row, 1));
}

void MainWindow::removeDoctorRow()
{
    if (!m_doctorModel || !m_doctorView)
        return;
    QModelIndexList selected = m_doctorView->selectionModel()->selectedRows();
    if (selected.isEmpty()) {
        const QModelIndex current = m_doctorView->currentIndex();
        if (current.isValid())
            selected << current.sibling(current.row(), 0);
    }
    if (selected.isEmpty()) {
        QMessageBox::information(this, QStringLiteral("未选择记录"),
                                 QStringLiteral("请先选中要删除的医生行。"));
        return;
    }
    if (QMessageBox::question(this, QStringLiteral("确认删除"),
                              QStringLiteral("确定删除选中的 %1 行医生记录吗？").arg(selected.size()),
                              QMessageBox::Yes | QMessageBox::No, QMessageBox::No)
        != QMessageBox::Yes)
        return;

    std::sort(selected.begin(), selected.end(),
              [](const QModelIndex &a, const QModelIndex &b) { return a.row() > b.row(); });
    for (const QModelIndex &index : selected)
        m_doctorModel->removeRow(index.row());
    if (!m_doctorModel->submitAll()) {
        showError(QStringLiteral("删除失败"), m_doctorModel->lastError().text());
        m_doctorModel->revertAll();
        return;
    }
    m_doctorModel->select();
    refreshChoices();
    DbHelper::instance().log(m_user, QStringLiteral("删除医生"),
                             QStringLiteral("共 %1 行").arg(selected.size()));
    refreshLog();
}

void MainWindow::saveDoctorChanges()
{
    if (!m_doctorModel)
        return;
    for (int row = 0; row < m_doctorModel->rowCount(); ++row) {
        const QString name =
            m_doctorModel->record(row).value(QStringLiteral("name")).toString().trimmed();
        if (name.isEmpty()) {
            QMessageBox::warning(this, QStringLiteral("数据校验未通过"),
                                 QStringLiteral("第 %1 行的医生姓名为空。").arg(row + 1));
            m_doctorView->selectRow(row);
            return;
        }
    }
    if (!m_doctorModel->submitAll()) {
        showError(QStringLiteral("保存失败"), m_doctorModel->lastError().text());
        return;
    }
    m_doctorModel->select();
    refreshChoices();
    DbHelper::instance().log(m_user, QStringLiteral("修改医生"), QStringLiteral("保存表格中的修改"));
    refreshLog();
    statusBar()->showMessage(QStringLiteral("医生信息已保存"), 3000);
}

void MainWindow::revertDoctorChanges()
{
    if (!m_doctorModel)
        return;
    m_doctorModel->revertAll();
    m_doctorModel->select();
}

// ------------------------------------------------------------------ 科室
void MainWindow::addDeptRow()
{
    if (!m_deptModel)
        return;
    const int row = m_deptModel->rowCount();
    m_deptModel->insertRow(row);
    m_deptView->selectRow(row);
    m_deptView->edit(m_deptModel->index(row, 1));
}

void MainWindow::removeDeptRow()
{
    if (!m_deptModel || !m_deptView)
        return;
    QModelIndexList selected = m_deptView->selectionModel()->selectedRows();
    if (selected.isEmpty()) {
        const QModelIndex current = m_deptView->currentIndex();
        if (current.isValid())
            selected << current.sibling(current.row(), 0);
    }
    if (selected.isEmpty()) {
        QMessageBox::information(this, QStringLiteral("未选择记录"),
                                 QStringLiteral("请先选中要删除的科室行。"));
        return;
    }
    if (QMessageBox::question(this, QStringLiteral("确认删除"),
                              QStringLiteral("确定删除选中的 %1 个科室吗？").arg(selected.size()),
                              QMessageBox::Yes | QMessageBox::No, QMessageBox::No)
        != QMessageBox::Yes)
        return;

    std::sort(selected.begin(), selected.end(),
              [](const QModelIndex &a, const QModelIndex &b) { return a.row() > b.row(); });
    for (const QModelIndex &index : selected)
        m_deptModel->removeRow(index.row());
    if (!m_deptModel->submitAll()) {
        showError(QStringLiteral("删除失败"), m_deptModel->lastError().text());
        m_deptModel->revertAll();
        return;
    }
    m_deptModel->select();
    refreshChoices();
    DbHelper::instance().log(m_user, QStringLiteral("删除科室"),
                             QStringLiteral("共 %1 个").arg(selected.size()));
    refreshLog();
}

void MainWindow::saveDeptChanges()
{
    if (!m_deptModel)
        return;
    for (int row = 0; row < m_deptModel->rowCount(); ++row) {
        const QString name =
            m_deptModel->record(row).value(QStringLiteral("name")).toString().trimmed();
        if (name.isEmpty()) {
            QMessageBox::warning(this, QStringLiteral("数据校验未通过"),
                                 QStringLiteral("第 %1 行的科室名称为空。").arg(row + 1));
            m_deptView->selectRow(row);
            return;
        }
    }
    if (!m_deptModel->submitAll()) {
        showError(QStringLiteral("保存失败"),
                  QStringLiteral("%1\n\n提示：科室名称有唯一约束，不能重复。")
                      .arg(m_deptModel->lastError().text()));
        return;
    }
    m_deptModel->select();
    refreshChoices();
    DbHelper::instance().log(m_user, QStringLiteral("修改科室"),
                             QStringLiteral("保存表格中的修改"));
    refreshLog();
    statusBar()->showMessage(QStringLiteral("科室信息已保存，患者表单下拉框已同步"), 3000);
}

void MainWindow::revertDeptChanges()
{
    if (!m_deptModel)
        return;
    m_deptModel->revertAll();
    m_deptModel->select();
}

// ------------------------------------------------------------------ 日志
void MainWindow::refreshLog()
{
    if (!m_logModel)
        return;
    m_logModel->setQuery(QStringLiteral(
        "SELECT id AS 编号, username AS 用户, action AS 操作, detail AS 详情, log_time AS 时间 "
        "FROM t_log ORDER BY id DESC LIMIT 200"), DbHelper::instance().db());
    if (m_logView)
        m_logView->horizontalHeader()->setStretchLastSection(true);
}

void MainWindow::clearLog()
{
    if (!m_dbReady)
        return;
    if (QMessageBox::question(this, QStringLiteral("确认清空"),
                              QStringLiteral("确定清空全部操作日志吗？该操作不可恢复。"),
                              QMessageBox::Yes | QMessageBox::No, QMessageBox::No)
        != QMessageBox::Yes)
        return;
    QSqlQuery query(DbHelper::instance().db());
    if (!query.exec(QStringLiteral("DELETE FROM t_log"))) {
        showError(QStringLiteral("清空失败"), query.lastError().text());
        return;
    }
    refreshLog();
    statusBar()->showMessage(QStringLiteral("操作日志已清空"), 3000);
}

// ------------------------------------------------------------------ 公共
void MainWindow::appendLog(const QString &action, const QString &detail)
{
    DbHelper::instance().log(m_user, action, detail);
}

void MainWindow::updateStatusBar(const QString &message)
{
    const int rows = m_patientModel ? m_patientModel->rowCount() : 0;
    QString text = QStringLiteral("患者记录：%1 条").arg(rows);
    if (!m_user.isEmpty())
        text += QStringLiteral("　|　当前用户：%1（%2）").arg(m_realName, m_role);
    if (!message.isEmpty())
        text = message + QStringLiteral("　|　") + text;
    statusBar()->showMessage(text, 6000);

    if (m_patientHint) {
        if (m_patientModel && !m_patientModel->filter().isEmpty())
            m_patientHint->setText(QStringLiteral("查询结果：%1 条").arg(rows));
        else
            m_patientHint->setText(QStringLiteral("共 %1 条记录").arg(rows));
    }
}

void MainWindow::refreshChoices()
{
    if (!m_dbReady || !m_patientView)
        return;
    const QStringList depts = DbHelper::instance().distinctValues(QStringLiteral("t_department"),
                                                                  QStringLiteral("name"));
    const QStringList doctors = DbHelper::instance().distinctValues(QStringLiteral("t_doctor"),
                                                                    QStringLiteral("name"));
    if (auto *delegate = qobject_cast<ComboBoxDelegate *>(m_patientView->itemDelegateForColumn(6)))
        delegate->setItems(depts);
    if (auto *delegate = qobject_cast<ComboBoxDelegate *>(m_patientView->itemDelegateForColumn(7)))
        delegate->setItems(doctors);
    if (m_doctorView) {
        if (auto *delegate =
                qobject_cast<ComboBoxDelegate *>(m_doctorView->itemDelegateForColumn(3)))
            delegate->setItems(depts);
    }
}

bool MainWindow::askSubmitPending(QSqlTableModel *model, const QString &what)
{
    if (!model || !model->isDirty())
        return true;

    const auto answer = QMessageBox::question(
        this, QStringLiteral("有未保存的修改"),
        QStringLiteral("%1还有未保存的修改，是否先保存？").arg(what),
        QMessageBox::Save | QMessageBox::Discard | QMessageBox::Cancel, QMessageBox::Save);
    if (answer == QMessageBox::Cancel)
        return false;
    if (answer == QMessageBox::Discard) {
        model->revertAll();
        model->select();
        return true;
    }
    if (!model->submitAll()) {
        showError(QStringLiteral("保存失败"), model->lastError().text());
        return false;
    }
    model->select();
    return true;
}

void MainWindow::showError(const QString &title, const QString &text)
{
    QMessageBox::critical(this, title, text);
}
