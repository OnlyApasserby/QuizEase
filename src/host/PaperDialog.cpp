#include "host/PaperDialog.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QMessageBox>
#include <QSignalBlocker>
#include <QSpinBox>
#include <QVBoxLayout>

#include <cmath>

namespace qe {

namespace {
const QList<QuestionType> kPaperTypes = {
    QuestionType::Single, QuestionType::Multiple, QuestionType::Judge,
    QuestionType::FillBlank, QuestionType::ShortAnswer, QuestionType::Proof
};
} // namespace

PaperDialog::PaperDialog(QuestionDao &dao, int bankId, QWidget *parent)
    : QDialog(parent), m_dao(dao), m_bankId(bankId > 0 ? bankId : dao.defaultBankId())
{
    setWindowTitle(QStringLiteral("抽题组卷"));
    resize(560, 480);
    m_templates = builtinPaperTemplates();

    auto *layout = new QVBoxLayout(this);

    auto *form = new QFormLayout;
    m_templateCombo = new QComboBox(this);
    for (const PaperTemplate &t : m_templates)
        m_templateCombo->addItem(t.name, t.id);
    form->addRow(QStringLiteral("组卷模板"), m_templateCombo);
    layout->addLayout(form);

    m_descLabel = new QLabel(this);
    m_descLabel->setWordWrap(true);
    layout->addWidget(m_descLabel);

    // 当前题库可用题量
    QMap<int, int> available;
    for (const Question &q : m_dao.questions(m_bankId))
        available[static_cast<int>(q.type)] += 1;
    QStringList availableParts;
    for (QuestionType t : kPaperTypes) {
        availableParts << QStringLiteral("%1 %2")
                              .arg(questionTypeDisplayName(t))
                              .arg(available.value(static_cast<int>(t), 0));
    }
    m_availableLabel = new QLabel(
        QStringLiteral("当前题库可用题量：%1").arg(availableParts.join(QStringLiteral(" · "))), this);
    m_availableLabel->setWordWrap(true);
    layout->addWidget(m_availableLabel);

    auto *countsForm = new QFormLayout;
    for (QuestionType t : kPaperTypes) {
        auto *spin = new QSpinBox(this);
        spin->setRange(0, 200);
        spin->setValue(0);
        m_spins.insert(static_cast<int>(t), spin);
        countsForm->addRow(questionTypeDisplayName(t), spin);
        connect(spin, QOverload<int>::of(&QSpinBox::valueChanged), this, [this](int) {
            updateTotal();
            updateTimeDefaults();
        });
    }
    layout->addLayout(countsForm);

    // 作答时间限制（EX2）：内置默认时间 + 按题型推算时间，可手动覆盖
    auto *timeForm = new QFormLayout;
    auto *timeRow = new QHBoxLayout;
    m_timeSpin = new QSpinBox(this);
    m_timeSpin->setRange(0, 600);
    m_timeSpin->setSuffix(QStringLiteral(" 分钟"));
    m_timeSpin->setValue(0);
    m_autoTimeCheck = new QCheckBox(QStringLiteral("使用内置默认时间"), this);
    m_autoTimeCheck->setChecked(true);
    timeRow->addWidget(m_timeSpin);
    timeRow->addWidget(m_autoTimeCheck);
    timeRow->addStretch(1);
    timeForm->addRow(QStringLiteral("作答时间限制"), timeRow);
    m_timeHintLabel = new QLabel(this);
    m_timeHintLabel->setWordWrap(true);
    timeForm->addRow(QString(), m_timeHintLabel);
    layout->addLayout(timeForm);
    connect(m_autoTimeCheck, &QCheckBox::toggled, this, [this](bool checked) {
        m_timeSpin->setEnabled(!checked);
        if (checked)
            updateTimeDefaults();
    });
    m_timeSpin->setEnabled(false);

    auto *totalRow = new QHBoxLayout;
    m_totalLabel = new QLabel(this);
    totalRow->addWidget(m_totalLabel);
    totalRow->addStretch(1);
    layout->addLayout(totalRow);

    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    layout->addWidget(buttons);
    connect(buttons, &QDialogButtonBox::accepted, this, [this]() {
        if (selections().isEmpty()) {
            QMessageBox::warning(this, QStringLiteral("抽题组卷"), QStringLiteral("请至少设置一种题型的抽题数量。"));
            return;
        }
        accept();
    });
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    connect(m_templateCombo, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, &PaperDialog::applyTemplate);

    applyTemplate(0);
}

void PaperDialog::applyTemplate(int index)
{
    if (index < 0 || index >= m_templates.size())
        return;
    const PaperTemplate &t = m_templates.at(index);
    m_descLabel->setText(t.description);

    QMap<int, int> counts;
    for (const PaperTemplateItem &item : t.items)
        counts.insert(static_cast<int>(item.type), item.count);
    for (QuestionType type : kPaperTypes) {
        if (QSpinBox *spin = m_spins.value(static_cast<int>(type), nullptr))
            spin->setValue(counts.value(static_cast<int>(type), 0));
    }
    updateTotal();
    updateTimeDefaults();
}

void PaperDialog::updateTotal()
{
    int total = 0;
    for (QuestionType type : kPaperTypes) {
        if (QSpinBox *spin = m_spins.value(static_cast<int>(type), nullptr))
            total += spin->value();
    }
    m_totalLabel->setText(QStringLiteral("本卷共抽取 %1 道题（若某题型不足，将按题库实际可用数量抽取并提示）")
                              .arg(total));
}

void PaperDialog::updateTimeDefaults()
{
    int total = 0;
    int objective = 0;
    int subjective = 0;
    for (QuestionType type : kPaperTypes) {
        QSpinBox *spin = m_spins.value(static_cast<int>(type), nullptr);
        const int count = spin ? spin->value() : 0;
        total += count;
        if (type == QuestionType::ShortAnswer || type == QuestionType::Proof)
            subjective += count;
        else
            objective += count;
    }
    const int builtinMinutes = total > 0 ? qMax(1, static_cast<int>(std::ceil(total * 1.5))) : 0;
    const int estimatedMinutes = total > 0
                                     ? qMax(1, objective * 1 + subjective * 5)
                                     : 0;
    m_timeHintLabel->setText(
        QStringLiteral("内置默认时间：%1 分钟（总题数 × 1.5 向上取整）；推算时间：%2 分钟"
                       "（客观题 1 分钟/题 + 主观题 5 分钟/题）；0 表示不限时")
            .arg(builtinMinutes).arg(estimatedMinutes));
    if (m_autoTimeCheck && m_autoTimeCheck->isChecked()) {
        const QSignalBlocker blocker(m_timeSpin);
        m_timeSpin->setValue(builtinMinutes);
    }
}

QString PaperDialog::paperTitle() const
{
    return m_templateCombo ? m_templateCombo->currentText() : QStringLiteral("自定义组卷");
}

QList<PaperTemplateItem> PaperDialog::selections() const
{
    QList<PaperTemplateItem> out;
    for (QuestionType type : kPaperTypes) {
        QSpinBox *spin = m_spins.value(static_cast<int>(type), nullptr);
        const int count = spin ? spin->value() : 0;
        if (count > 0)
            out.append(PaperTemplateItem{ type, count });
    }
    return out;
}

int PaperDialog::timeLimitSeconds() const
{
    return m_timeSpin ? m_timeSpin->value() * 60 : 0;
}

} // namespace qe
