#include "qe_types.h"

namespace qe {

QString questionTypeToString(QuestionType type)
{
    switch (type) {
    case QuestionType::Single:      return QStringLiteral("single");
    case QuestionType::Multiple:    return QStringLiteral("multiple");
    case QuestionType::Judge:       return QStringLiteral("judge");
    case QuestionType::FillBlank:   return QStringLiteral("fillblank");
    case QuestionType::ShortAnswer: return QStringLiteral("shortanswer");
    case QuestionType::Proof:       return QStringLiteral("proof");
    }
    return QStringLiteral("single");
}

QuestionType questionTypeFromString(const QString &text)
{
    const QString s = text.trimmed().toLower();
    if (s == QLatin1String("multiple"))    return QuestionType::Multiple;
    if (s == QLatin1String("judge"))       return QuestionType::Judge;
    if (s == QLatin1String("fillblank"))   return QuestionType::FillBlank;
    if (s == QLatin1String("shortanswer")) return QuestionType::ShortAnswer;
    if (s == QLatin1String("proof"))       return QuestionType::Proof;
    return QuestionType::Single;           // 未知按单选容错
}

QString questionTypeDisplayName(QuestionType type)
{
    switch (type) {
    case QuestionType::Single:      return QStringLiteral("单选题");
    case QuestionType::Multiple:    return QStringLiteral("多选题");
    case QuestionType::Judge:       return QStringLiteral("判断题");
    case QuestionType::FillBlank:   return QStringLiteral("填空题");
    case QuestionType::ShortAnswer: return QStringLiteral("简答题");
    case QuestionType::Proof:       return QStringLiteral("证明题");
    }
    return QStringLiteral("单选题");
}

bool isObjective(QuestionType type)
{
    return type != QuestionType::ShortAnswer && type != QuestionType::Proof;
}

bool hasProvidedAnswer(const Question &question, const AnswerValue &answer)
{
    switch (question.type) {
    case QuestionType::Single:
    case QuestionType::Multiple:
    case QuestionType::Judge:
        return !answer.selected.isEmpty();
    case QuestionType::FillBlank:
        if (answer.blanks.isEmpty())
            return false;
        for (const QString &blank : answer.blanks) {
            if (blank.trimmed().isEmpty())
                return false;
        }
        return true;
    case QuestionType::ShortAnswer:
    case QuestionType::Proof:
        return !answer.text.trimmed().isEmpty();
    }
    return false;
}

bool AnswerValue::isEmpty() const
{
    return selected.isEmpty() && blanks.isEmpty() && text.trimmed().isEmpty();
}

GradeResult GradeResult::subjective(bool attempted)
{
    GradeResult r;
    r.isObjective = false;
    r.attempted = attempted;
    r.correct = false;
    r.score = 0.0;
    r.maxScore = 0.0;
    r.feedback = attempted ? QStringLiteral("已作答（主观题不计分，可对照参考答案自评）")
                           : QStringLiteral("未作答");
    return r;
}

} // namespace qe
