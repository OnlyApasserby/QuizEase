#pragma once
// ============================================================================
//  PaperDialog —— 抽题组卷对话框（EX1）
//  选择内置组卷模板并按题型调整抽题数量，显示当前题库可用题量。
// ============================================================================
#include "core/PaperTemplates.h"
#include "core/QuestionDao.h"

#include <QDialog>
#include <QList>
#include <QMap>

class QCheckBox;
class QComboBox;
class QLabel;
class QSpinBox;

namespace qe {

class PaperDialog : public QDialog
{
    Q_OBJECT
public:
    explicit PaperDialog(QuestionDao &dao, int bankId, QWidget *parent = nullptr);

    QString paperTitle() const;
    QList<PaperTemplateItem> selections() const;
    int timeLimitSeconds() const;

private:
    void applyTemplate(int index);
    void updateTotal();
    void updateTimeDefaults();

    QuestionDao &m_dao;
    int m_bankId = 0;
    QList<PaperTemplate> m_templates;
    QComboBox *m_templateCombo = nullptr;
    QLabel *m_descLabel = nullptr;
    QLabel *m_availableLabel = nullptr;
    QLabel *m_totalLabel = nullptr;
    QLabel *m_timeHintLabel = nullptr;
    QSpinBox *m_timeSpin = nullptr;
    QCheckBox *m_autoTimeCheck = nullptr;
    QMap<int, QSpinBox *> m_spins;
};

} // namespace qe
