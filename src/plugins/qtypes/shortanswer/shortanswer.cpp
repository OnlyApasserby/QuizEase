#include "api/ianswerwidget.h"
#include "plugins/qtypes/common/common.h"

#include <QtPlugin>

namespace qe {

class ShortAnswerPlugin : public QObject, public IQuestionTypePlugin
{
    Q_OBJECT
    Q_PLUGIN_METADATA(IID "quizease.IQuestionTypePlugin/1.0")
    Q_INTERFACES(qe::IQuestionTypePlugin)
public:
    QString pluginId() const override { return QStringLiteral("qtype.shortanswer"); }
    QString displayName() const override { return QStringLiteral("简答题"); }
    QString pluginKind() const override { return QStringLiteral("qtype"); }
    QuestionType questionType() const override { return QuestionType::ShortAnswer; }

    AnswerEditor *createEditor(QWidget *parent) override
    {
        return new qtype::TextAnswerEditor(parent);
    }

    GradeResult grade(const Question &, const AnswerValue &answer) const override
    {
        // 主观题：只标记是否做过，不评分、不计入总成绩（用户确认 #3）
        return GradeResult::subjective(!answer.text.trimmed().isEmpty());
    }
};

} // namespace qe

#include "shortanswer.moc"
