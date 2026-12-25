#include "common.h"

#include <QCheckBox>
#include <QRadioButton>
#include <QTextEdit>
#include <QVBoxLayout>

namespace qe::qtype {

QString normalizeBlank(const QString &text, bool ignoreCase)
{
    QString s = text.trimmed().simplified();
    if (ignoreCase)
        s = s.toLower();
    return s;
}

OptionAnswerEditor::OptionAnswerEditor(bool exclusive, QWidget *parent)
    : AnswerEditor(parent), m_exclusive(exclusive)
{
    m_group = new QButtonGroup(this);
    m_group->setExclusive(exclusive);
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    connect(m_group, &QButtonGroup::idClicked, this, &AnswerEditor::answerChanged);
}

void OptionAnswerEditor::rebuild(const QStringList &options)
{
    for (QAbstractButton *button : m_buttons) {
        m_group->removeButton(button);
        delete button;
    }
    m_buttons.clear();

    auto *layout = qobject_cast<QVBoxLayout *>(this->layout());
    int index = 0;
    for (const QString &text : options) {
        QAbstractButton *button = m_exclusive
                    ? static_cast<QAbstractButton *>(new QRadioButton(text, this))
                    : static_cast<QAbstractButton *>(new QCheckBox(text, this));
        m_group->addButton(button, index);
        m_buttons.append(button);
        layout->addWidget(button);
        ++index;
    }
}

void OptionAnswerEditor::configure(const Question &question)
{
    rebuild(question.options);
}

AnswerValue OptionAnswerEditor::collectAnswer() const
{
    AnswerValue value;
    if (m_exclusive) {
        const int id = m_group->checkedId();
        if (id >= 0)
            value.selected.append(id);
    } else {
        for (int i = 0; i < m_buttons.size(); ++i) {
            if (m_buttons.at(i)->isChecked())
                value.selected.append(i);
        }
    }
    return value;
}

void OptionAnswerEditor::restoreAnswer(const AnswerValue &value)
{
    for (QAbstractButton *button : m_buttons)
        button->setChecked(false);
    for (int id : value.selected) {
        if (id >= 0 && id < m_buttons.size())
            m_buttons.at(id)->setChecked(true);
    }
}

void OptionAnswerEditor::setReadOnly(bool readOnly)
{
    for (QAbstractButton *button : m_buttons)
        button->setEnabled(!readOnly);
}

BlankAnswerEditor::BlankAnswerEditor(QWidget *parent)
    : AnswerEditor(parent)
{
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
}

void BlankAnswerEditor::rebuild(int blankCount)
{
    for (QLineEdit *edit : m_edits)
        delete edit;
    m_edits.clear();

    auto *layout = qobject_cast<QVBoxLayout *>(this->layout());
    const int count = qMax(1, blankCount);
    for (int i = 0; i < count; ++i) {
        auto *edit = new QLineEdit(this);
        edit->setPlaceholderText(QStringLiteral("第 %1 空").arg(i + 1));
        m_edits.append(edit);
        layout->addWidget(edit);
        connect(edit, &QLineEdit::textChanged, this, &AnswerEditor::answerChanged);
    }
}

void BlankAnswerEditor::configure(const Question &question)
{
    rebuild(qMax(1, question.blankAnswers.size()));
}

AnswerValue BlankAnswerEditor::collectAnswer() const
{
    AnswerValue value;
    for (QLineEdit *edit : m_edits)
        value.blanks.append(edit->text());
    return value;
}

void BlankAnswerEditor::restoreAnswer(const AnswerValue &value)
{
    for (int i = 0; i < m_edits.size(); ++i)
        m_edits.at(i)->setText(i < value.blanks.size() ? value.blanks.at(i) : QString());
}

void BlankAnswerEditor::setReadOnly(bool readOnly)
{
    for (QLineEdit *edit : m_edits)
        edit->setReadOnly(readOnly);
}

TextAnswerEditor::TextAnswerEditor(QWidget *parent)
    : AnswerEditor(parent)
{
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    m_edit = new QTextEdit(this);
    m_edit->setMinimumHeight(140);
    m_edit->setAcceptRichText(false);   // 纯文本 LaTeX
    layout->addWidget(m_edit);
    connect(m_edit, &QTextEdit::textChanged, this, &AnswerEditor::answerChanged);
}

void TextAnswerEditor::configure(const Question &)
{
    m_edit->clear();
}

AnswerValue TextAnswerEditor::collectAnswer() const
{
    AnswerValue value;
    value.text = m_edit->toPlainText();
    return value;
}

void TextAnswerEditor::restoreAnswer(const AnswerValue &value)
{
    m_edit->setPlainText(value.text);
}

void TextAnswerEditor::setReadOnly(bool readOnly)
{
    m_edit->setReadOnly(readOnly);
}

} // namespace qe::qtype
