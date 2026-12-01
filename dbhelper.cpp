#include "dbhelper.h"

#include <QDateTime>
#include <QDebug>
#include <QSqlError>
#include <QSqlQuery>
#include <QVariant>

const char *DbHelper::kConnectionName = "hospital_connection";

DbHelper &DbHelper::instance()
{
    static DbHelper helper;
    return helper;
}

QSqlDatabase DbHelper::db() const
{
    return m_db;
}

bool DbHelper::isOpen() const
{
    return m_db.isValid() && m_db.isOpen();
}

bool DbHelper::open(const QString &dbPath, QString *error)
{
    if (isOpen())
        return true;

    if (!QSqlDatabase::isDriverAvailable(QStringLiteral("QSQLITE"))) {
        if (error)
            *error = QStringLiteral("未找到 QSQLITE 驱动，请检查 Qt 的 sqldrivers 插件目录。");
        return false;
    }

    if (QSqlDatabase::contains(kConnectionName))
        m_db = QSqlDatabase::database(kConnectionName, false);
    else
        m_db = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), kConnectionName);

    m_db.setDatabaseName(dbPath);
    if (!m_db.open()) {
        if (error)
            *error = QStringLiteral("打开数据库失败：%1").arg(m_db.lastError().text());
        return false;
    }
    m_path = dbPath;

    // SQLite 默认不校验外键，这里打开，配合建表时的 REFERENCES 才能真正约束
    QSqlQuery pragma(m_db);
    pragma.exec(QStringLiteral("PRAGMA foreign_keys = ON"));

    if (!createTables(error))
        return false;
    if (!seedData(error))
        return false;
    return true;
}

void DbHelper::close()
{
    if (m_db.isValid() && m_db.isOpen())
        m_db.close();
}

bool DbHelper::createTables(QString *error)
{
    const QStringList ddl = {
        QStringLiteral(
            "CREATE TABLE IF NOT EXISTS t_user ("
            " id INTEGER PRIMARY KEY AUTOINCREMENT,"
            " username TEXT NOT NULL UNIQUE,"
            " password TEXT NOT NULL,"
            " real_name TEXT NOT NULL,"
            " role TEXT NOT NULL DEFAULT '医生')"),
        QStringLiteral(
            "CREATE TABLE IF NOT EXISTS t_department ("
            " id INTEGER PRIMARY KEY AUTOINCREMENT,"
            " name TEXT NOT NULL UNIQUE,"
            " location TEXT,"
            " phone TEXT)"),
        QStringLiteral(
            "CREATE TABLE IF NOT EXISTS t_doctor ("
            " id INTEGER PRIMARY KEY AUTOINCREMENT,"
            " name TEXT NOT NULL,"
            " title TEXT,"
            " dept TEXT,"
            " phone TEXT,"
            " reg_fee REAL DEFAULT 0)"),
        QStringLiteral(
            "CREATE TABLE IF NOT EXISTS t_patient ("
            " id INTEGER PRIMARY KEY AUTOINCREMENT,"
            " name TEXT NOT NULL,"
            " gender TEXT NOT NULL DEFAULT '男',"
            " age INTEGER DEFAULT 0,"
            " id_card TEXT,"
            " phone TEXT,"
            " dept TEXT,"
            " doctor TEXT,"
            " diagnose TEXT,"
            " visit_date TEXT,"
            " fee REAL DEFAULT 0)"),
        QStringLiteral(
            "CREATE TABLE IF NOT EXISTS t_log ("
            " id INTEGER PRIMARY KEY AUTOINCREMENT,"
            " username TEXT,"
            " action TEXT,"
            " detail TEXT,"
            " log_time TEXT)"),
    };

    QSqlQuery query(m_db);
    for (const QString &sql : ddl) {
        if (!query.exec(sql)) {
            if (error)
                *error = QStringLiteral("建表失败：%1").arg(query.lastError().text());
            return false;
        }
    }
    return true;
}

bool DbHelper::seedData(QString *error)
{
    QSqlQuery query(m_db);

    // 已有用户就不再写入初始数据，避免每次启动重复插入
    if (query.exec(QStringLiteral("SELECT COUNT(*) FROM t_user")) && query.next()) {
        if (query.value(0).toInt() > 0)
            return true;
    }

    m_db.transaction();
    bool ok = true;
    QString message;

    auto run = [&](const QString &sql, const QVariantList &values) {
        QSqlQuery q(m_db);
        q.prepare(sql);
        for (const QVariant &v : values)
            q.addBindValue(v);
        if (!q.exec()) {
            ok = false;
            message = q.lastError().text();
        }
    };

    run(QStringLiteral("INSERT INTO t_user(username,password,real_name,role) VALUES(?,?,?,?)"),
        {"admin", "123456", "系统管理员", "管理员"});
    run(QStringLiteral("INSERT INTO t_user(username,password,real_name,role) VALUES(?,?,?,?)"),
        {"zhangys", "123456", "张永生", "医生"});
    run(QStringLiteral("INSERT INTO t_user(username,password,real_name,role) VALUES(?,?,?,?)"),
        {"linurse", "123456", "林小护", "护士"});

    const QList<QStringList> depts = {
        {"内科", "门诊楼 2 层", "0769-22861001"},
        {"外科", "门诊楼 3 层", "0769-22861002"},
        {"儿科", "门诊楼 1 层", "0769-22861003"},
        {"骨科", "住院楼 4 层", "0769-22861004"},
        {"眼科", "门诊楼 4 层", "0769-22861005"},
    };
    for (const QStringList &d : depts)
        run(QStringLiteral("INSERT INTO t_department(name,location,phone) VALUES(?,?,?)"),
            {d.at(0), d.at(1), d.at(2)});

    const QList<QStringList> doctors = {
        {"张永生", "主任医师", "内科", "13800000001", "25"},
        {"李慧敏", "副主任医师", "内科", "13800000002", "18"},
        {"王建国", "主任医师", "外科", "13800000003", "30"},
        {"陈小满", "主治医师", "儿科", "13800000004", "15"},
        {"赵启明", "副主任医师", "骨科", "13800000005", "20"},
    };
    for (const QStringList &d : doctors)
        run(QStringLiteral("INSERT INTO t_doctor(name,title,dept,phone,reg_fee) VALUES(?,?,?,?,?)"),
            {d.at(0), d.at(1), d.at(2), d.at(3), d.at(4)});

    const QList<QStringList> patients = {
        {"刘志强", "男", "45", "441900197901011234", "13912340001", "内科", "张永生", "高血压", "2026-11-20", "86.5"},
        {"何美玲", "女", "32", "441900199201054567", "13912340002", "内科", "李慧敏", "急性胃炎", "2026-11-21", "120.0"},
        {"周文轩", "男", "8", "441900201703128901", "13912340003", "儿科", "陈小满", "上呼吸道感染", "2026-11-21", "65.0"},
        {"吴嘉怡", "女", "27", "441900199806302345", "13912340004", "外科", "王建国", "阑尾炎术后复查", "2026-11-22", "210.0"},
        {"郑国强", "男", "61", "441900196405176789", "13912340005", "骨科", "赵启明", "腰椎间盘突出", "2026-11-22", "150.0"},
        {"孙晓雯", "女", "24", "441900200102093456", "13912340006", "眼科", "张永生", "结膜炎", "2026-11-23", "58.0"},
        {"黄伟成", "男", "39", "441900198507224321", "13912340007", "外科", "王建国", "胆囊结石", "2026-11-23", "320.0"},
        {"林秀英", "女", "55", "441900196911085678", "13912340008", "内科", "李慧敏", "2 型糖尿病", "2026-11-24", "95.0"},
        {"罗子豪", "男", "16", "441900200909138765", "13912340009", "骨科", "赵启明", "运动性扭伤", "2026-11-24", "110.0"},
        {"梁静怡", "女", "29", "441900199707061122", "13912340010", "儿科", "陈小满", "孕前检查咨询", "2026-11-25", "40.0"},
        {"许志远", "男", "52", "441900197403249988", "13912340011", "内科", "张永生", "冠心病随访", "2026-11-25", "128.0"},
        {"冯可欣", "女", "6", "441900202004017766", "13912340012", "儿科", "陈小满", "手足口病", "2026-11-26", "88.0"},
    };
    for (const QStringList &p : patients)
        run(QStringLiteral("INSERT INTO t_patient(name,gender,age,id_card,phone,dept,doctor,"
                           "diagnose,visit_date,fee) VALUES(?,?,?,?,?,?,?,?,?,?)"),
            {p.at(0), p.at(1), p.at(2), p.at(3), p.at(4), p.at(5), p.at(6), p.at(7),
             p.at(8), p.at(9)});

    run(QStringLiteral("INSERT INTO t_log(username,action,detail,log_time) VALUES(?,?,?,?)"),
        {"system", "初始化", "创建数据库并写入初始数据",
         QDateTime::currentDateTime().toString(QStringLiteral("yyyy-MM-dd HH:mm:ss"))});

    if (!ok) {
        m_db.rollback();
        if (error)
            *error = QStringLiteral("写入初始数据失败：%1").arg(message);
        return false;
    }
    if (!m_db.commit()) {
        if (error)
            *error = QStringLiteral("提交初始数据失败：%1").arg(m_db.lastError().text());
        return false;
    }
    return true;
}

QStringList DbHelper::distinctValues(const QString &table, const QString &column)
{
    QStringList values;
    QSqlQuery query(m_db);
    // 表名、列名来自代码常量而不是用户输入，这里直接用字符串拼接
    if (query.exec(QStringLiteral("SELECT DISTINCT %1 FROM %2 WHERE %1 IS NOT NULL AND %1 <> '' "
                                  "ORDER BY %1").arg(column, table))) {
        while (query.next())
            values << query.value(0).toString();
    }
    return values;
}

bool DbHelper::log(const QString &user, const QString &action, const QString &detail)
{
    QSqlQuery query(m_db);
    query.prepare(QStringLiteral(
        "INSERT INTO t_log(username,action,detail,log_time) VALUES(?,?,?,?)"));
    query.addBindValue(user);
    query.addBindValue(action);
    query.addBindValue(detail);
    query.addBindValue(QDateTime::currentDateTime().toString(QStringLiteral("yyyy-MM-dd HH:mm:ss")));
    return query.exec();
}
