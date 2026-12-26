#pragma once
// ============================================================================
//  QuestionExtractorPlugin —— 规则化题目抽取插件
//  从 MinerU 产出的 Markdown 中按题号 / 选项 / 答案 / 解析规则切题，
//  识别六种题型与答案结构，产出候选题供人工校对后入库。
// ============================================================================
#include "api/iextractor.h"

#include <QObject>
#include <QtPlugin>

namespace qe {

class QuestionExtractorPlugin : public QObject, public IQuestionExtractor
{
    Q_OBJECT
    Q_PLUGIN_METADATA(IID "quizease.IQuestionExtractor/1.0")
    Q_INTERFACES(qe::IQuestionExtractor qe::IPlugin)

public:
    QString pluginId() const override { return QStringLiteral("extractor.rule"); }
    QString displayName() const override { return QStringLiteral("规则化题目抽取"); }
    QString pluginKind() const override { return QStringLiteral("extractor"); }

    QList<QuestionCandidate> extract(const QString &markdown,
                                      QStringList *warnings = nullptr) const override;
    QList<AnswerEntry> extractAnswers(const QString &markdown,
                                      QStringList *warnings = nullptr) const override;
    QList<QuestionCandidate> mergeAnswers(const QList<QuestionCandidate> &candidates,
                                          const QList<AnswerEntry> &answers,
                                          QStringList *warnings = nullptr) const override;
};

} // namespace qe
