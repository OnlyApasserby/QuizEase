#pragma once
// ============================================================================
//  iplugin.h —— 插件根契约
//  所有插件（题型插件 / 文档解析插件 / 题目抽取插件）都实现本接口，
//  宿主通过 QPluginLoader 加载并按更具体的接口 qobject_cast。
// ============================================================================
#include <QObject>
#include <QString>

namespace qe {

class IPlugin
{
public:
    virtual ~IPlugin() = default;
    virtual QString pluginId() const = 0;       // 唯一标识，如 qtype.single
    virtual QString displayName() const = 0;    // 中文展示名
    virtual QString pluginKind() const = 0;     // qtype / parser / extractor
};

} // namespace qe

Q_DECLARE_INTERFACE(qe::IPlugin, "quizease.IPlugin/1.0")
