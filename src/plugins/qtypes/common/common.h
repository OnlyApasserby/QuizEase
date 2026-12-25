#pragma once
// ============================================================================
//  qtypes/common —— 题型插件共享实现辅助
//  仅依赖 qe_api；各题型插件链接本静态库以避免重复代码。
// ============================================================================
#include "api/ianswerwidget.h"

#include <QAbstractButton>
#include <QButtonGroup>
#include <QLineEdit>
#include <QList>
#include <QString>
#include <QStringList>
#include <QTextEdit>
#include <QVBoxLayout>

namespace qe::qtype {

// 归一化填空答案：去首尾空白、压缩空白、可选忽略大小写
QString normalizeBlank(const QString &text, bool ignoreCase = true);

// 选项型作答控件（单选/判断=互斥 QRadioButton；多选=QCheckBox）
class OptionAnswerEditor : public AnswerEditor
{
    Q_OBJECT
public:
    OptionAnswerEditor(bool exclusive, QWidget *parent = nullptr);

    void configure(const Question &question) override;
    AnswerValue collectAnswer() const override;
    void restoreAnswer(const AnswerValue &value) override;
    void setReadOnly(bool readOnly) override;

private:
    void rebuild(const QStringList &options);

    bool m_exclusive = true;
    QButtonGroup *m_group = nullptr;
    QList<QAbstractButton *> m_buttons;
};

// 填空型作答控件：按空数动态生成 QLineEdit
class BlankAnswerEditor : public AnswerEditor
{
    Q_OBJECT
public:
    explicit BlankAnswerEditor(QWidget *parent = nullptr);

    void configure(const Question &question) override;
    AnswerValue collectAnswer() const override;
    void restoreAnswer(const AnswerValue &value) override;
    void setReadOnly(bool readOnly) override;

private:
    void rebuild(int blankCount);

    QList<QLineEdit *> m_edits;
};

// 文本型作答控件（简答/证明）：QTextEdit
class TextAnswerEditor : public AnswerEditor
{
    Q_OBJECT
public:
    explicit TextAnswerEditor(QWidget *parent = nullptr);

    void configure(const Question &question) override;
    AnswerValue collectAnswer() const override;
    void restoreAnswer(const AnswerValue &value) override;
    void setReadOnly(bool readOnly) override;

private:
    QTextEdit *m_edit = nullptr;
};

} // namespace qe::qtype
