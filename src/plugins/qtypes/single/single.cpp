#include "api/ianswerwidget.h"
#include "plugins/qtypes/common/common.h"

#include <QtPlugin>

namespace qe {

class SingleChoicePlugin : public QObject, public IQuestionTypePlugin
{
    Q_OBJECT
    Q_PLUGIN_METADATA(IID "quizease.IQuestionTypePlugin/1.0")
    Q_INTERFACES(qe::IQuestionTypePlugin)
public:
    QString pluginId() const override { return QStringLiteral("qtype.single"); }
    QString displayName() const override { return QStringLiteral("单选题"); }
    QString pluginKind() const override { return QStringLiteral("qtype"); }
    QuestionType questionType() const override { return QuestionType::Single; }

    AnswerEditor *createEditor(QWidget *parent) override
    {
        return new qtype::OptionAnswerEditor(true, parent);
    }

    GradeResult grade(const Question &question, const AnswerValue &answer) const override
    {
        GradeResult result;
        result.isObjective = true;
        result.attempted = !answer.selected.isEmpty();
        result.maxScore = question.score;
        result.correct = result.attempted && answer.selected.size() == 1
                         && question.correctOptions.size() == 1
                         && answer.selected.first() == question.correctOptions.first();
        result.score = result.correct ? question.score : 0.0;
        result.feedback = result.correct ? QStringLiteral("正确")
                                         : QStringLiteral("错误");
        return result;
    }
};

} // namespace qe

#include "single.moc"
