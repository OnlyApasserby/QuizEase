#pragma once
// ============================================================================
//  StatisticsDialog —— 练习统计（仅展示已完成会话；仅客观题计分）
// ============================================================================
#include "core/QuestionDao.h"

#include <QDialog>

class QTableWidget;

namespace qe {

class StatisticsDialog : public QDialog
{
    Q_OBJECT
public:
    explicit StatisticsDialog(const StatisticsSummary &summary, QWidget *parent = nullptr);

private:
    QTableWidget *m_table = nullptr;
};

} // namespace qe
