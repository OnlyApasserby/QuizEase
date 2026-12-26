#include "host/BrowserLauncher.h"

#include <QDebug>
#include <QDesktopServices>
#include <QDir>
#include <QFileInfo>
#include <QProcess>
#include <QSettings>
#include <QStandardPaths>
#include <QStringList>

namespace qe {

namespace {

QStringList edgeCandidatePaths()
{
    QStringList candidates;
    const QStringList roots = {
        QStringLiteral("ProgramFiles(x86)"), QStringLiteral("ProgramFiles"),
        QStringLiteral("ProgramW6432"), QStringLiteral("LOCALAPPDATA")
    };
    for (const QString &root : roots) {
        const QString base = qEnvironmentVariable(root.toUtf8().constData());
        if (!base.isEmpty())
            candidates << QDir(base).filePath(QStringLiteral("Microsoft/Edge/Application/msedge.exe"));
    }
    return candidates;
}

QString edgeFromRegistry()
{
#ifdef Q_OS_WIN
    const QStringList keys = {
        QStringLiteral("HKEY_LOCAL_MACHINE\\SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\"
                       "App Paths\\msedge.exe"),
        QStringLiteral("HKEY_CURRENT_USER\\SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\"
                       "App Paths\\msedge.exe"),
        QStringLiteral("HKEY_LOCAL_MACHINE\\SOFTWARE\\WOW6432Node\\Microsoft\\Windows\\"
                       "CurrentVersion\\App Paths\\msedge.exe")
    };
    for (const QString &key : keys) {
        QSettings settings(key, QSettings::NativeFormat);
        const QString value = settings.value(QStringLiteral(".")).toString().trimmed();
        if (!value.isEmpty())
            return QDir::toNativeSeparators(value);
    }
#endif
    return QString();
}

bool isRunnableFile(const QString &path)
{
    if (path.trimmed().isEmpty())
        return false;
    const QFileInfo info(path);
    return info.exists() && info.isFile();
}

bool openWithSystem(const QUrl &url)
{
    return QDesktopServices::openUrl(url);
}

} // namespace

QString BrowserLauncher::locateEdge()
{
    const QString fromRegistry = edgeFromRegistry();
    if (isRunnableFile(fromRegistry))
        return fromRegistry;
    for (const QString &candidate : edgeCandidatePaths()) {
        const QString native = QDir::toNativeSeparators(candidate);
        if (isRunnableFile(native))
            return native;
    }
    const QString fromPath = QStandardPaths::findExecutable(QStringLiteral("msedge.exe"));
    return isRunnableFile(fromPath) ? fromPath : QString();
}

bool BrowserLauncher::open(const QUrl &url, QString *channel, QString *error)
{
    if (!url.isValid()) {
        if (error) *error = QStringLiteral("链接无效");
        return false;
    }
    const QString edge = locateEdge();
    if (!edge.isEmpty()) {
        if (QProcess::startDetached(edge, { QString::fromLatin1(url.toEncoded()) })) {
            if (channel) *channel = QStringLiteral("Edge：%1").arg(edge);
            return true;
        }
        qWarning() << "[BrowserLauncher] Edge 启动失败，回退系统默认浏览器：" << edge;
    }
    if (openWithSystem(url)) {
        if (channel) *channel = QStringLiteral("系统默认浏览器");
        return true;
    }
    if (error) *error = QStringLiteral("无法打开浏览器");
    return false;
}

} // namespace qe
