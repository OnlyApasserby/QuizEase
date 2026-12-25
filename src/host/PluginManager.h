#pragma once
// ============================================================================
//  PluginManager —— 宿主插件加载器
//  运行期扫描 <exe 目录>/plugins，按契约接口注册；不编译期链接任何具体插件。
// ============================================================================
#include "api/idocumentparser.h"
#include "api/iextractor.h"
#include "api/ianswerwidget.h"

#include <QHash>
#include <QList>
#include <QObject>
#include <QStringList>

namespace qe {

class PluginManager : public QObject
{
    Q_OBJECT
public:
    explicit PluginManager(QObject *parent = nullptr);

    // 加载插件目录；返回实际加载的插件数，错误信息写入 warnings
    int loadPlugins(const QString &pluginDir, QStringList *warnings = nullptr);
    static QString defaultPluginDir();

    IQuestionTypePlugin *questionTypePlugin(QuestionType type) const;
    IDocumentParser *documentParser() const;
    IQuestionExtractor *questionExtractor() const;
    QList<IPlugin *> allPlugins() const { return m_all; }

private:
    QHash<QuestionType, IQuestionTypePlugin *> m_qtypePlugins;
    IDocumentParser *m_parser = nullptr;
    IQuestionExtractor *m_extractor = nullptr;
    QList<IPlugin *> m_all;
    QList<QObject *> m_loaded;   // 保持插件实例存活
};

} // namespace qe
