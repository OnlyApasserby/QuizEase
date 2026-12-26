// ============================================================================
//  Database.cpp —— SQLite 连接与脚本执行实现（拷贝自 LPP 并改造）
// ============================================================================
#include "core/Database.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSqlError>
#include <QSqlQuery>
#include <QtDebug>

namespace qe {

namespace {
const char *const kDefaultConnectionName = "qe_main";

bool ensureColumn(QSqlDatabase db, const QString &table, const QString &column,
                  const QString &ddl, QString *errorMessage)
{
    QSqlQuery info(db);
    if (!info.exec(QStringLiteral("PRAGMA table_info(%1)").arg(table))) {
        if (errorMessage)
            *errorMessage = QStringLiteral("读取表结构失败：%1").arg(info.lastError().text());
        return false;
    }
    bool exists = false;
    while (info.next()) {
        if (info.value(1).toString() == column) {
            exists = true;
            break;
        }
    }
    if (exists)
        return true;
    QSqlQuery alter(db);
    if (!alter.exec(QStringLiteral("ALTER TABLE %1 ADD COLUMN %2").arg(table, ddl))) {
        if (errorMessage)
            *errorMessage = QStringLiteral("迁移表 %1 失败：%2").arg(table, alter.lastError().text());
        return false;
    }
    qInfo() << "[Database] migrated column" << table + "." + column;
    return true;
}
} // namespace

Database::Database(QObject *parent)
    : QObject(parent)
{
}

Database::~Database()
{
    close();
}

bool Database::open(const QString &filePath, const QString &connectionName)
{
    close();

    m_connectionName = connectionName.isEmpty() ? QString::fromLatin1(kDefaultConnectionName)
                                               : connectionName;
    m_filePath = filePath;

    const QFileInfo info(filePath);
    if (!info.absoluteDir().exists()) {
        if (!QDir().mkpath(info.absolutePath())) {
            reportError(QStringLiteral("无法创建数据库目录：%1").arg(info.absolutePath()), nullptr);
            return false;
        }
    }

    if (!QSqlDatabase::isDriverAvailable(QStringLiteral("QSQLITE"))) {
        reportError(QStringLiteral("当前 Qt 未提供 QSQLITE 驱动，请检查 sqldrivers 插件是否部署。"), nullptr);
        return false;
    }

    QSqlDatabase db = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), m_connectionName);
    db.setDatabaseName(filePath);
    if (!db.open()) {
        reportError(QStringLiteral("打开数据库失败：%1").arg(db.lastError().text()), nullptr);
        QSqlDatabase::removeDatabase(m_connectionName);
        m_ownsConnection = false;
        return false;
    }
    m_ownsConnection = true;

    QSqlQuery pragma(db);
    if (!pragma.exec(QStringLiteral("PRAGMA foreign_keys = ON"))) {
        reportError(QStringLiteral("开启外键约束失败：%1").arg(pragma.lastError().text()), nullptr);
    }
    if (!pragma.exec(QStringLiteral("PRAGMA journal_mode = WAL")))
        qWarning() << "[Database] 启用 WAL 失败：" << pragma.lastError().text();

    return true;
}

void Database::close()
{
    if (!m_connectionName.isEmpty() && QSqlDatabase::contains(m_connectionName)) {
        {
            QSqlDatabase db = QSqlDatabase::database(m_connectionName, false);
            if (db.isOpen())
                db.close();
        }
        if (m_ownsConnection)
            QSqlDatabase::removeDatabase(m_connectionName);
    }
    m_ownsConnection = false;
}

bool Database::isOpen() const
{
    if (m_connectionName.isEmpty() || !QSqlDatabase::contains(m_connectionName))
        return false;
    return QSqlDatabase::database(m_connectionName, false).isOpen();
}

QSqlDatabase Database::database() const
{
    return QSqlDatabase::database(m_connectionName, false);
}

bool Database::ensureSchema(QString *errorMessage)
{
    if (!executeScriptFile(QStringLiteral(":/sql/schema.sql"), errorMessage))
        return false;
    // EX1 兼容迁移：旧库的 wrong_questions 表缺少分类/标签列时增量补列
    QSqlDatabase db = database();
    if (!ensureColumn(db, QStringLiteral("wrong_questions"), QStringLiteral("category"),
                      QStringLiteral("category TEXT NOT NULL DEFAULT '未分类'"), errorMessage)
        || !ensureColumn(db, QStringLiteral("wrong_questions"), QStringLiteral("tags"),
                         QStringLiteral("tags TEXT NOT NULL DEFAULT '[]'"), errorMessage)) {
        reportError(errorMessage ? *errorMessage : QStringLiteral("数据库迁移失败"), errorMessage);
        return false;
    }
    // EX2 兼容迁移：旧 session_papers 表补时间限制与开始时间列
    if (!ensureColumn(db, QStringLiteral("session_papers"), QStringLiteral("time_limit_seconds"),
                      QStringLiteral("time_limit_seconds INTEGER NOT NULL DEFAULT 0"), errorMessage)
        || !ensureColumn(db, QStringLiteral("session_papers"), QStringLiteral("started_at"),
                         QStringLiteral("started_at TEXT NOT NULL DEFAULT ''"), errorMessage)) {
        reportError(errorMessage ? *errorMessage : QStringLiteral("数据库迁移失败"), errorMessage);
        return false;
    }
    return true;
}

bool Database::seedIfEmpty(QString *errorMessage)
{
    if (!isOpen()) {
        reportError(QStringLiteral("数据库尚未打开，无法导入种子数据。"), errorMessage);
        return false;
    }

    QSqlQuery query(database());
    if (!query.exec(QStringLiteral("SELECT COUNT(*) FROM questions")) || !query.next()) {
        reportError(QStringLiteral("检查题库数据失败：%1").arg(query.lastError().text()), errorMessage);
        return false;
    }
    if (query.value(0).toInt() > 0)
        return true;

    if (!executeScriptFile(QStringLiteral(":/sql/seed.sql"), errorMessage))
        return false;

    qInfo() << "[Database] 已导入种子数据";
    return true;
}

bool Database::executeScript(const QString &script, QString *errorMessage)
{
    if (!isOpen()) {
        reportError(QStringLiteral("数据库尚未打开，脚本执行被忽略。"), errorMessage);
        return false;
    }

    const QStringList statements = splitStatements(script);
    QSqlDatabase db = database();
    const bool useTransaction = db.transaction();

    for (const QString &statement : statements) {
        QSqlQuery query(db);
        if (!query.exec(statement)) {
            const QString message = QStringLiteral("SQL 执行失败：%1\n语句：%2")
                                        .arg(query.lastError().text(), statement.left(160));
            if (useTransaction)
                db.rollback();
            reportError(message, errorMessage);
            return false;
        }
    }

    if (useTransaction && !db.commit()) {
        reportError(QStringLiteral("提交事务失败：%1").arg(db.lastError().text()), errorMessage);
        db.rollback();
        return false;
    }
    return true;
}

bool Database::executeScriptFile(const QString &path, QString *errorMessage)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        reportError(QStringLiteral("无法读取 SQL 脚本：%1").arg(path), errorMessage);
        return false;
    }
    const QString script = QString::fromUtf8(file.readAll());
    file.close();
    return executeScript(script, errorMessage);
}

bool Database::transaction()
{
    if (!isOpen())
        return false;
    return database().transaction();
}

bool Database::commit()
{
    if (!isOpen())
        return false;
    return database().commit();
}

void Database::rollback()
{
    if (isOpen())
        database().rollback();
}

QString Database::defaultDatabasePath()
{
    // 与 portable 发布产物同目录（exe 所在目录）
    const QString dir = QCoreApplication::applicationDirPath();
    return QDir(dir).filePath(QStringLiteral("quiz_ease.db"));
}

QStringList Database::splitStatements(const QString &script)
{
    QStringList statements;
    QString current;
    bool inSingleQuote = false;
    bool inLineComment = false;

    const int length = script.size();
    for (int i = 0; i < length; ++i) {
        const QChar ch = script.at(i);
        const QChar next = (i + 1 < length) ? script.at(i + 1) : QChar();

        if (inLineComment) {
            if (ch == QLatin1Char('\n')) {
                inLineComment = false;
                current.append(ch);
            }
            continue;
        }

        if (!inSingleQuote && ch == QLatin1Char('-') && next == QLatin1Char('-')) {
            inLineComment = true;
            ++i;
            continue;
        }

        if (ch == QLatin1Char('\'')) {
            inSingleQuote = !inSingleQuote;
            current.append(ch);
            continue;
        }

        if (!inSingleQuote && ch == QLatin1Char(';')) {
            const QString trimmed = current.trimmed();
            if (!trimmed.isEmpty())
                statements << trimmed;
            current.clear();
            continue;
        }

        current.append(ch);
    }

    const QString tail = current.trimmed();
    if (!tail.isEmpty())
        statements << tail;

    return statements;
}

void Database::reportError(const QString &message, QString *errorMessage)
{
    m_lastError = message;
    if (errorMessage)
        *errorMessage = message;
    qWarning().noquote() << "[Database]" << message;
    emit errorOccurred(message);
}

} // namespace qe
