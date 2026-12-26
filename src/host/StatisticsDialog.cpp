#include "host/StatisticsDialog.h"

#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QPushButton>
#include <QTableWidget>
#include <QTableWidgetItem>
#include <QVBoxLayout>

namespace qe {

StatisticsDialog::StatisticsDialog(const StatisticsSummary &summary, QWidget *parent)
    : QDialog(parent)
{
    setWindowTitle(QStringLiteral("练习统计"));
    resize(920, 520);

    auto *layout = new QVBoxLayout(this);

    auto *summaryLabel = new QLabel(
        QStringLiteral("已完成练习：%1 次\n"
                       "客观题：答对 %2 / %3 题，得分 %4 / %5（百分制 %6%%）\n"
                       "主观题：已做 %7 / %8 题（不计分）    "
                       "自评：已掌握 %9 · 部分掌握 %10 · 未掌握 %11\n"
                       "错题本：%12 题")
            .arg(summary.sessionCount)
            .arg(summary.objectiveCorrect).arg(summary.objectiveTotal)
            .arg(summary.earnedScore, 0, 'g', 2).arg(summary.maxScore, 0, 'g', 2)
            .arg(summary.scorePercent, 0, 'f', 1)
            .arg(summary.subjectiveAttempted).arg(summary.subjectiveTotal)
            .arg(summary.selfMastered).arg(summary.selfPartial).arg(summary.selfWeak)
            .arg(summary.wrongQuestionCount),
        this);
    summaryLabel->setWordWrap(true);
    layout->addWidget(summaryLabel);

    const QStringList headers = {
        QStringLiteral("会话"), QStringLiteral("开始时间"), QStringLiteral("结束时间"),
        QStringLiteral("客观题（对/总）"), QStringLiteral("得分（得分/满分）"),
        QStringLiteral("百分制"), QStringLiteral("主观题（做/总）")
    };
    m_table = new QTableWidget(summary.recentSessions.size(), headers.size(), this);
    m_table->setHorizontalHeaderLabels(headers);
    m_table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_table->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    m_table->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);
    m_table->horizontalHeader()->setSectionResizeMode(2, QHeaderView::Stretch);

    for (int row = 0; row < summary.recentSessions.size(); ++row) {
        const SessionStatistics &s = summary.recentSessions.at(row);
        m_table->setItem(row, 0, new QTableWidgetItem(QString::number(s.sessionId)));
        m_table->setItem(row, 1, new QTableWidgetItem(s.createdAt));
        m_table->setItem(row, 2, new QTableWidgetItem(s.finishedAt));
        m_table->setItem(row, 3, new QTableWidgetItem(
                                     QStringLiteral("%1 / %2").arg(s.objectiveCorrect).arg(s.objectiveTotal)));
        m_table->setItem(row, 4, new QTableWidgetItem(
                                     QStringLiteral("%1 / %2")
                                         .arg(s.earnedScore, 0, 'g', 2).arg(s.maxScore, 0, 'g', 2)));
        m_table->setItem(row, 5, new QTableWidgetItem(QStringLiteral("%1%").arg(s.scorePercent, 0, 'f', 1)));
        m_table->setItem(row, 6, new QTableWidgetItem(
                                     QStringLiteral("%1 / %2").arg(s.subjectiveAttempted).arg(s.subjectiveTotal)));
    }
    layout->addWidget(m_table, 1);

    auto *bottom = new QHBoxLayout;
    bottom->addStretch(1);
    auto *closeButton = new QPushButton(QStringLiteral("关闭"), this);
    connect(closeButton, &QPushButton::clicked, this, &QDialog::accept);
    bottom->addWidget(closeButton);
    layout->addLayout(bottom);
}

} // namespace qe
