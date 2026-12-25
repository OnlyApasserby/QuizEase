#include "host/PluginManager.h"

#include <QCoreApplication>
#include <QDir>
#include <QPluginLoader>
#include <QtDebug>

namespace qe {

PluginManager::PluginManager(QObject *parent)
    : QObject(parent)
{
}

QString PluginManager::defaultPluginDir()
{
    return QDir(QCoreApplication::applicationDirPath()).filePath(QStringLiteral("plugins"));
}

int PluginManager::loadPlugins(const QString &pluginDir, QStringList *warnings)
{
    QDir dir(pluginDir);
    if (!dir.exists()) {
        if (warnings) warnings->append(QStringLiteral("插件目录不存在：%1").arg(pluginDir));
        return 0;
    }

    const QStringList entries = dir.entryList(QStringList() << QStringLiteral("*.dll")
                                                           << QStringLiteral("*.so")
                                                           << QStringLiteral("*.dylib"),
                                              QDir::Files);
    int loaded = 0;
    for (const QString &entry : entries) {
        const QString path = dir.absoluteFilePath(entry);
        QPluginLoader loader(path);
        QObject *instance = loader.instance();
        if (!instance) {
            if (warnings) warnings->append(QStringLiteral("加载插件失败 %1：%2")
                                               .arg(entry, loader.errorString()));
            continue;
        }
        m_loaded.append(instance);

        if (auto *qtype = qobject_cast<IQuestionTypePlugin *>(instance)) {
            m_qtypePlugins.insert(qtype->questionType(), qtype);
            m_all.append(qtype);
            ++loaded;
        } else if (auto *parser = qobject_cast<IDocumentParser *>(instance)) {
            m_parser = parser;
            m_all.append(parser);
            ++loaded;
        } else if (auto *extractor = qobject_cast<IQuestionExtractor *>(instance)) {
            m_extractor = extractor;
            m_all.append(extractor);
            ++loaded;
        } else {
            if (warnings) warnings->append(QStringLiteral("插件未实现任何契约：%1").arg(entry));
        }
    }
    return loaded;
}

IQuestionTypePlugin *PluginManager::questionTypePlugin(QuestionType type) const
{
    return m_qtypePlugins.value(type, nullptr);
}

IDocumentParser *PluginManager::documentParser() const
{
    return m_parser;
}

IQuestionExtractor *PluginManager::questionExtractor() const
{
    return m_extractor;
}

} // namespace qe
