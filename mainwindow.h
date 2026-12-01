#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QMainWindow>
#include <QString>

class QStackedWidget;
class QLineEdit;
class QLabel;
class QListWidget;
class QTableView;
class QComboBox;
class QSqlTableModel;
class QSqlQueryModel;
class QToolBar;
class QAction;
class QPushButton;

class MainWindow : public QMainWindow
{
    Q_OBJECT
public:
    explicit MainWindow(QWidget *parent = nullptr);
    ~MainWindow() override;

private slots:
    void doLogin();
    void doLogout();
    void onNavChanged(int row);

    void onSearch();
    void onResetSearch();
    void onRefreshAll();

    void addPatient();
    void removePatient();
    void savePatientChanges();
    void revertPatientChanges();

    void addDoctorRow();
    void removeDoctorRow();
    void saveDoctorChanges();
    void revertDoctorChanges();

    void addDeptRow();
    void removeDeptRow();
    void saveDeptChanges();
    void revertDeptChanges();

    void refreshLog();
    void clearLog();

    void focusSearch();

private:
    QWidget *createLoginPage();
    QWidget *createWorkPage();
    QWidget *createPatientPage();
    QWidget *createDoctorPage();
    QWidget *createDeptPage();
    QWidget *createLogPage();
    void createToolBar();

    void preparePatientModel();
    void prepareDoctorModel();
    void prepareDeptModel();
    void prepareLogModel();

    bool checkLogin(const QString &user, const QString &pwd);
    void enterWorkPage();
    void appendLog(const QString &action, const QString &detail);
    void updateStatusBar(const QString &message = QString());
    void refreshChoices();
    bool askSubmitPending(QSqlTableModel *model, const QString &what);
    void showError(const QString &title, const QString &text);

    // 登录页
    QStackedWidget *m_stack = nullptr;
    QLineEdit *m_userEdit = nullptr;
    QLineEdit *m_pwdEdit = nullptr;
    QLabel *m_loginTip = nullptr;
    QPushButton *m_loginButton = nullptr;

    // 主页面
    QListWidget *m_nav = nullptr;
    QStackedWidget *m_content = nullptr;
    QLabel *m_pageTitle = nullptr;
    QLabel *m_userLabel = nullptr;

    QTableView *m_patientView = nullptr;
    QTableView *m_doctorView = nullptr;
    QTableView *m_deptView = nullptr;
    QTableView *m_logView = nullptr;

    QSqlTableModel *m_patientModel = nullptr;
    QSqlTableModel *m_doctorModel = nullptr;
    QSqlTableModel *m_deptModel = nullptr;
    QSqlQueryModel *m_logModel = nullptr;

    QLabel *m_patientHint = nullptr;

    // 代码化构建的工具栏
    QToolBar *m_toolBar = nullptr;
    QComboBox *m_fieldCombo = nullptr;
    QLineEdit *m_keywordEdit = nullptr;
    QAction *m_searchAction = nullptr;
    QAction *m_resetAction = nullptr;
    QAction *m_refreshAction = nullptr;
    QAction *m_logoutAction = nullptr;

    QString m_user;
    QString m_realName;
    QString m_role;
    bool m_dbReady = false;
};

#endif // MAINWINDOW_H
