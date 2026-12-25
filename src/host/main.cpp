// ============================================================================
//  QuizEase 启动入口
//  接线顺序遵循 qt-ui 规范：先设 Fusion，再注入全局黑底白字样式表，然后建窗口。
// ============================================================================
#include "core/AppConfig.h"
#include "core/Database.h"
#include "core/QuestionDao.h"
#include "host/MainWindow.h"
#include "host/PluginManager.h"

#include <QApplication>
#include <QFile>
#include <QMessageBox>
#include <QStyle>
#include <QStyleFactory>
#include <QStyleHints>
#include <QtDebug>

namespace {
QString loadGlobalStyleSheet()
{
    QFile file(QStringLiteral(":/qt-ui/default.qss"));
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text))
        return QString();
    return QString::fromUtf8(file.readAll());
}
} // namespace

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    QApplication::setApplicationName(QStringLiteral("QuizEase"));
    QApplication::setOrganizationName(QStringLiteral("QuizEase"));

    if (QStyle *fusion = QStyleFactory::create(QStringLiteral("Fusion")))
        app.setStyle(fusion);
    app.setStyleSheet(loadGlobalStyleSheet());
#if QT_VERSION >= QT_VERSION_CHECK(6, 8, 0)
    QGuiApplication::styleHints()->setColorScheme(Qt::ColorScheme::Dark);
#endif

    qe::Database db;
    QString err;
    if (!db.open(qe::Database::defaultDatabasePath()) || !db.ensureSchema(&err)
        || !db.seedIfEmpty(&err)) {
        QMessageBox::critical(nullptr, QStringLiteral("数据库错误"),
                              QStringLiteral("无法初始化题库数据库：%1\n路径：%2")
                                  .arg(err, qe::Database::defaultDatabasePath()));
        return 1;
    }

    qe::QuestionDao dao(db);
    qe::PluginManager plugins;
    QStringList warnings;
    const int loaded = plugins.loadPlugins(qe::PluginManager::defaultPluginDir(), &warnings);
    if (loaded == 0) {
        QMessageBox::warning(nullptr, QStringLiteral("插件未加载"),
                             QStringLiteral("未能在 plugins 目录加载任何题型插件。\n目录：%1\n%2")
                                 .arg(qe::PluginManager::defaultPluginDir(),
                                      warnings.join(QLatin1String("\n"))));
    }
    qInfo() << "[QuizEase] loaded plugins:" << loaded << "db:" << db.filePath();

    qe::MainWindow window(plugins, dao);
    window.show();
    return app.exec();
}
