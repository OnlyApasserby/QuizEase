# P2-002 QObject 派生接口的插件 Q_INTERFACES 声明

- 模块：`src/plugins/parser/mineru_parser/mineru_parser.h`、`src/api/idocumentparser.h`
- 分层：`build`
- 严重度：`major`

## 问题

把 LPP 的 `MineruService` 改造成 `IDocumentParser` 插件时连续踩三处编译/加载坑：
1. `class X : public QObject, public IDocumentParser` 双重继承 QObject（AUTOMOC 报错 `inherits from two QObject subclasses`）；
2. 去掉直接 QObject 基类后，构造函数初始化列表仍写 `QObject(parent)`（C2614）；
3. `IDocumentParser` 无接收 `QObject*` 的构造函数（C2665）；
4. 插件声明 `Q_INTERFACES(qe::IPlugin)` 导致 `QPluginLoader` 能加载 DLL，但 `qobject_cast<IDocumentParser*>` 返回空（插件未被宿主识别为解析插件）。

## 原因

`IDocumentParser` 因需发信号而继承 `QObject` 并带 `Q_OBJECT`，因此插件只能单继承它；`qobject_cast<T*>` 依靠 `Q_DECLARE_INTERFACE` 的 IID 与 moc 生成的 `Q_INTERFACES` 元数据匹配，声明错误的接口会导致转换失败而不报错。

## 解决方案

- `IDocumentParser : public QObject, public IPlugin`，显式提供 `explicit IDocumentParser(QObject *parent = nullptr) : QObject(parent) {}`；
- 插件 `class MineruParserPlugin : public IDocumentParser`，构造函数初始化 `IDocumentParser(parent)`；
- 插件 `Q_PLUGIN_METADATA(IID "quizease.IDocumentParser/1.0")` + `Q_INTERFACES(qe::IDocumentParser)`（声明自身接口而非 `IPlugin`）。

## 预防措施

新增「带信号的 QObject 派生接口」插件时，按上述四步模板实现，并在 `tst_grading::allEightPluginsLoad` 中用 `qobject_cast` 逐一验证接口转换结果，而不只是检查 DLL 能否加载。
