#ifndef DBHELPER_H
#define DBHELPER_H

#include <QSqlDatabase>
#include <QString>
#include <QStringList>

// 数据库访问的唯一入口（单例）。
// 界面层不直接持有 QSqlDatabase，所有连接、建表、初始数据、日志都从这里走，
// 这样“连接失败”只有一处需要处理，也方便以后换成 MySQL / SQL Server。
class DbHelper
{
public:
    static DbHelper &instance();

    bool open(const QString &dbPath, QString *error = nullptr);
    void close();
    bool isOpen() const;
    QSqlDatabase db() const;
    QString databasePath() const { return m_path; }

    // 取某一列的全部取值（用于代理里的下拉框）
    QStringList distinctValues(const QString &table, const QString &column);

    // 写一条操作日志
    bool log(const QString &user, const QString &action, const QString &detail);

private:
    DbHelper() = default;
    Q_DISABLE_COPY(DbHelper)

    bool createTables(QString *error);
    bool seedData(QString *error);

    QSqlDatabase m_db;
    QString m_path;
    static const char *kConnectionName;
};

#endif // DBHELPER_H
