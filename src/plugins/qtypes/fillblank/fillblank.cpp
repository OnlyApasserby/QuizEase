#include "api/ianswerwidget.h"
#include "plugins/qtypes/common/common.h"

#include <QtPlugin>

namespace qe {

class FillBlankPlugin : public QObject, public IQuestionTypePlugin
{
    Q_OBJECT
    Q_PLUGIN_METADATA(IID "quizease.IQuestionTypePlugin/1.0")
    Q_INTERFACES(qe::IQuestionTypePlugin)
public:
    QString pluginId() const override { return QStringLiteral("qtype.fillblank"); }
    QString displayName() const override { return QStringLiteral("填空题"); }
    QString pluginKind() const override { return QStringLiteral("qtype"); }
    QuestionType questionType() const override { return QuestionType::FillBlank; }

    AnswerEditor *createEditor(QWidget *parent) override
    {
        return new qtype::BlankAnswerEditor(parent);
    }

    GradeResult grade(const Question &question, const AnswerValue &answer) const override
    {
        GradeResult result;
        result.isObjective = true;
        result.attempted = !answer.blanks.isEmpty();
        result.maxScore = question.score;

        const int count = question.blankAnswers.size();
        bool allCorrect = count > 0 && answer.blanks.size() >= count;
        int correctBlanks = 0;
        for (int i = 0; i < count && i < answer.blanks.size(); ++i) {
            const QString actual = qtype::normalizeBlank(answer.blanks.at(i));
            const QStringList accepted = question.blankAnswers.at(i).split(
                QLatin1Char('|'), Qt::SkipEmptyParts);
            bool matched = false;
            for (const QString &candidate : accepted) {
                if (qtype::normalizeBlank(candidate) == actual) {
                    matched = true;
                    break;
                }
            }
            if (matched) ++correctBlanks;
            else allCorrect = false;
        }
        // 全部空正确才得分；部分得分可按需扩展
        result.correct = allCorrect;
        result.score = allCorrect ? question.score : 0.0;
        result.feedback = allCorrect ? QStringLiteral("正确")
                                     : QStringLiteral("错误（正确 %1/%2 空）")
                                           .arg(correctBlanks).arg(count);
        return result;
    }
};

} // namespace qe

#include "fillblank.moc"
