#pragma once
// ============================================================================
//  Database —— SQLite 连接与脚本执行（拷贝自 LPP 并改造）
//  改造点：defaultDatabasePath() 返回 exe 所在目录/quiz_ease.db，
//          与 portable 发布产物同目录（用户确认 #6）。
// ============================================================================
#include <QObject>
#include <QSqlDatabase>
#include <QString>
#include <QStringList>

namespace qe {

class Database : public QObject
{
    Q_OBJECT
public:
    explicit Database(QObject *parent = nullptr);
    ~Database() override;

    bool open(const QString &filePath, const QString &connectionName = QString());
    void close();
    bool isOpen() const;

    bool ensureSchema(QString *errorMessage = nullptr);
    bool seedIfEmpty(QString *errorMessage = nullptr);
    bool executeScript(const QString &script, QString *errorMessage = nullptr);
    bool executeScriptFile(const QString &path, QString *errorMessage = nullptr);

    bool transaction();
    bool commit();
    void rollback();

    QSqlDatabase database() const;
    QString connectionName() const { return m_connectionName; }
    QString filePath() const { return m_filePath; }
    QString lastError() const { return m_lastError; }

    // exe 所在目录/quiz_ease.db（portable 同目录）
    static QString defaultDatabasePath();
    static QStringList splitStatements(const QString &script);

signals:
    void errorOccurred(const QString &message);

private:
    void reportError(const QString &message, QString *errorMessage);

    QString m_connectionName;
    QString m_filePath;
    QString m_lastError;
    bool m_ownsConnection = false;
};

} // namespace qe
