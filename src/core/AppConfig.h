#pragma once
// ============================================================================
//  AppConfig —— 应用配置（QSettings + 环境变量）
//  MinerU Token 读取顺序：环境变量 MINERU_TOKEN -> QSettings（用户确认 #2）
// ============================================================================
#include <QObject>
#include <QString>

namespace qe {

class AppConfig : public QObject
{
    Q_OBJECT
public:
    explicit AppConfig(QObject *parent = nullptr);

    QString mineruToken() const;
    void setMineruToken(const QString &token);
    bool hasMineruToken() const;

    QString mineruBaseUrl() const;
    void setMineruBaseUrl(const QString &url);

    int requestTimeoutMs() const { return 30000; }

private:
    QString m_token;   // 由环境变量或 QSettings 加载的缓存
};

} // namespace qe
