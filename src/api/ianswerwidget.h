#pragma once
// ============================================================================
//  ianswidget.h —— 题型插件契约
//  一个题型插件同时提供「作答控件」与「判分规则」，保证两者内聚。
//  宿主不硬编码具体题型分支：按 QuestionType 从注册表取对应插件。
// ============================================================================
#include "iplugin.h"
#include "qe_types.h"

#include <QWidget>

namespace qe {

// 所有题型作答控件的共同基类：统一收集/恢复/只读接口
class AnswerEditor : public QWidget
{
    Q_OBJECT
public:
    explicit AnswerEditor(QWidget *parent = nullptr) : QWidget(parent) {}
    ~AnswerEditor() override = default;

    virtual AnswerValue collectAnswer() const = 0;
    virtual void restoreAnswer(const AnswerValue &value) = 0;
    virtual void setReadOnly(bool readOnly) = 0;
    // 按题目配置控件（选项、空数等），由宿主在展示题目时调用
    virtual void configure(const Question &question) = 0;

signals:
    void answerChanged();
};

class IQuestionTypePlugin : public IPlugin
{
public:
    virtual ~IQuestionTypePlugin() = default;
    virtual QuestionType questionType() const = 0;
    virtual AnswerEditor *createEditor(QWidget *parent = nullptr) = 0;
    virtual GradeResult grade(const Question &question, const AnswerValue &answer) const = 0;
};

} // namespace qe

Q_DECLARE_INTERFACE(qe::IQuestionTypePlugin, "quizease.IQuestionTypePlugin/1.0")
