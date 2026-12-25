#include "api/ianswerwidget.h"
#include "plugins/qtypes/common/common.h"

#include <QtPlugin>

#include <algorithm>

namespace qe {

class MultipleChoicePlugin : public QObject, public IQuestionTypePlugin
{
    Q_OBJECT
    Q_PLUGIN_METADATA(IID "quizease.IQuestionTypePlugin/1.0")
    Q_INTERFACES(qe::IQuestionTypePlugin)
public:
    QString pluginId() const override { return QStringLiteral("qtype.multiple"); }
    QString displayName() const override { return QStringLiteral("多选题"); }
    QString pluginKind() const override { return QStringLiteral("qtype"); }
    QuestionType questionType() const override { return QuestionType::Multiple; }

    AnswerEditor *createEditor(QWidget *parent) override
    {
        return new qtype::OptionAnswerEditor(false, parent);
    }

    GradeResult grade(const Question &question, const AnswerValue &answer) const override
    {
        GradeResult result;
        result.isObjective = true;
        result.attempted = !answer.selected.isEmpty();
        result.maxScore = question.score;

        QList<int> selected = answer.selected;
        QList<int> expected = question.correctOptions;
        std::sort(selected.begin(), selected.end());
        std::sort(expected.begin(), expected.end());
        selected.erase(std::unique(selected.begin(), selected.end()), selected.end());
        expected.erase(std::unique(expected.begin(), expected.end()), expected.end());
        // 集合相等判分，不依赖选项顺序
        result.correct = result.attempted && !expected.isEmpty() && selected == expected;
        result.score = result.correct ? question.score : 0.0;
        result.feedback = result.correct ? QStringLiteral("正确")
                                         : QStringLiteral("错误（多选需与正确答案完全一致）");
        return result;
    }
};

} // namespace qe

#include "multiple.moc"
