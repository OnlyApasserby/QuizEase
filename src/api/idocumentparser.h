#pragma once
// ============================================================================
//  idocumentparser.h —— 文档解析插件契约（P2 实现）
//  输入 PDF/DOC/DOCX/XLS/XLSX，统一产出 Markdown 中间表示。
// ============================================================================
#include "iplugin.h"
#include "qe_types.h"

#include <QStringList>

namespace qe {

class IDocumentParser : public QObject, public IPlugin
{
    Q_OBJECT
public:
    explicit IDocumentParser(QObject *parent = nullptr) : QObject(parent) {}
    virtual ~IDocumentParser() = default;
    virtual QStringList supportedExtensions() const = 0;   // 小写不含点，如 pdf/docx/xlsx
    virtual bool canParse(const QString &filePath) const = 0;

    // 异步解析：完成后 emit parsed() / failed()，progress 为 0~100
    virtual void parse(const QString &filePath) = 0;
    virtual void cancel() = 0;

signals:
    void progressChanged(int percent, const QString &stage);
    void parsed(const qe::ParseResult &result);
    void failed(const QString &message);
    void canceled();
};

} // namespace qe

Q_DECLARE_INTERFACE(qe::IDocumentParser, "quizease.IDocumentParser/1.0")
