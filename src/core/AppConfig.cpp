#include "core/AppConfig.h"

#include <QSettings>
#include <QtGlobal>

namespace qe {

AppConfig::AppConfig(QObject *parent)
    : QObject(parent)
{
    QSettings settings;
    m_token = qEnvironmentVariable("MINERU_TOKEN").trimmed();
    if (m_token.isEmpty())
        m_token = settings.value(QStringLiteral("mineru/token")).toString().trimmed();
}

QString AppConfig::mineruToken() const
{
    // 环境变量优先（每次读取，便于运行期设置）
    const QString env = qEnvironmentVariable("MINERU_TOKEN").trimmed();
    return env.isEmpty() ? m_token : env;
}

void AppConfig::setMineruToken(const QString &token)
{
    m_token = token.trimmed();
    QSettings settings;
    settings.setValue(QStringLiteral("mineru/token"), m_token);
    settings.sync();
}

bool AppConfig::hasMineruToken() const
{
    return !mineruToken().isEmpty();
}

QString AppConfig::mineruBaseUrl() const
{
    QSettings settings;
    return settings.value(QStringLiteral("mineru/baseUrl"),
                          QStringLiteral("https://mineru.net/api/v4")).toString();
}

void AppConfig::setMineruBaseUrl(const QString &url)
{
    QSettings settings;
    settings.setValue(QStringLiteral("mineru/baseUrl"), url.trimmed());
    settings.sync();
}

} // namespace qe
