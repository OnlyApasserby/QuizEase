#pragma once
// ============================================================================
//  iextractor.h —— 题目抽取插件契约（P2 实现）
//  把 Markdown 中间表示切分为候选题列表，供人工校对后入库。
// ============================================================================
#include "iplugin.h"
#include "qe_types.h"

#include <QList>

namespace qe {

class IQuestionExtractor : public IPlugin
{
public:
    virtual ~IQuestionExtractor() = default;
    virtual QList<QuestionCandidate> extract(const QString &markdown,
                                              QStringList *warnings = nullptr) const = 0;

    // 从评分标准 / 答案文档中解析答案（HTML 答案表 + 编号段落参考答案）
    virtual QList<AnswerEntry> extractAnswers(const QString &markdown,
                                              QStringList *warnings = nullptr) const = 0;

    // 按「分节分类 + 题号」把答案合并进候选题（返回合并后的新列表）
    virtual QList<QuestionCandidate> mergeAnswers(const QList<QuestionCandidate> &candidates,
                                                  const QList<AnswerEntry> &answers,
                                                  QStringList *warnings = nullptr) const = 0;
};

} // namespace qe

Q_DECLARE_INTERFACE(qe::IQuestionExtractor, "quizease.IQuestionExtractor/1.0")
