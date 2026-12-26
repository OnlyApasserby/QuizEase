#pragma once
// ============================================================================
//  QuestionDao —— 题库与练习记录的数据访问层
//  职责：只负责 SQL 与「行 <-> POCO」转换，UI / 插件不直接触碰 QSqlDatabase。
// ============================================================================
#include "api/qe_types.h"
#include "core/Database.h"

#include <QList>
#include <QMap>
#include <QObject>
#include <QStringList>

namespace qe {

struct BankInfo {
    int id = 0;
    QString name;
    QString description;
    int questionCount = 0;
};

// 一次练习会话中已保存的单题作答（用于会话恢复）
struct SessionRecord {
    int questionId = 0;
    AnswerValue answer;
    GradeResult grade;
    int selfAssessment = -1;   // -1 未自评；0 未掌握；1 部分掌握；2 已掌握
};

// 错题本条目
struct WrongQuestionInfo {
    int questionId = 0;
    int wrongCount = 0;
    QString source;            // practice / assessment / manual
    QString lastWrongAt;
    QString category;          // 分类整理，默认「未分类」
    QStringList tags;          // 自定义标签
};

// 单次完整练习的统计
struct SessionStatistics {
    int sessionId = 0;
    int bankId = 0;
    QString createdAt;
    QString finishedAt;
    int objectiveTotal = 0;
    int objectiveCorrect = 0;
    double earnedScore = 0.0;
    double maxScore = 0.0;
    double scorePercent = 0.0;
    int subjectiveTotal = 0;
    int subjectiveAttempted = 0;
};

// 汇总统计（仅基于已完成会话的客观题得分；主观题只统计是否做过与自评）
struct StatisticsSummary {
    int sessionCount = 0;
    int objectiveTotal = 0;
    int objectiveCorrect = 0;
    double earnedScore = 0.0;
    double maxScore = 0.0;
    double scorePercent = 0.0;
    int subjectiveTotal = 0;
    int subjectiveAttempted = 0;
    int selfMastered = 0;
    int selfPartial = 0;
    int selfWeak = 0;
    int wrongQuestionCount = 0;
    QList<SessionStatistics> recentSessions;
};

class QuestionDao : public QObject
{
    Q_OBJECT
public:
    explicit QuestionDao(Database &db, QObject *parent = nullptr);

    QList<BankInfo> banks() const;
    QList<BankInfo> searchBanks(const QString &keyword) const;
    int defaultBankId() const;
    int addBank(const QString &name, const QString &description, QString *error = nullptr);
    bool updateBank(int id, const QString &name, const QString &description,
                    QString *error = nullptr);
    bool deleteBank(int id, QString *error = nullptr);
    int questionCountInBank(int bankId) const;

    QList<Question> questions(int bankId = 0, QuestionType typeFilter = QuestionType::Single,
                              bool filterByType = false) const;
    QList<Question> searchQuestions(int bankId, const QString &keyword,
                                    QuestionType typeFilter = QuestionType::Single,
                                    bool filterByType = false) const;
    QList<Question> sampleQuestions(int bankId, QuestionType type, int count) const;
    Question questionById(int id) const;
    bool insertQuestion(const Question &q, int *newId = nullptr, QString *error = nullptr);
    bool updateQuestion(const Question &q, QString *error = nullptr);
    bool deleteQuestion(int id, QString *error = nullptr);
    bool insertQuestions(const QList<Question> &questions, QString *error = nullptr);

    // 练习会话
    int startSession(int bankId);
    int activeSession(int bankId) const;          // 最近一次未完成会话，0 表示无
    int startOrResumeSession(int bankId);         // 有未完成会话则恢复，否则新建
    QList<SessionRecord> sessionRecords(int sessionId) const;
    bool saveAnswer(int sessionId, const Question &q, const AnswerValue &answer,
                    const GradeResult &grade);
    PracticeSummary finishSession(int sessionId, const QString &finishedAt = QString());

    // 主观题自评（0 未掌握 / 1 部分掌握 / 2 已掌握）与恢复位置
    bool saveSelfAssessment(int sessionId, int questionId, int level);
    bool saveLastQuestion(int sessionId, int questionId);
    int lastQuestion(int sessionId) const;

    // 组卷（EX1）：会话试卷题号与标题持久化（支持会话恢复）
    bool saveSessionPaper(int sessionId, const QString &title, const QList<int> &questionIds,
                          int timeLimitSeconds = 0);
    QString sessionPaperTitle(int sessionId) const;
    QList<int> sessionPaperQuestionIds(int sessionId) const;
    int sessionPaperTimeLimit(int sessionId) const;
    QString sessionPaperStartedAt(int sessionId) const;
    bool clearSessionPaper(int sessionId);

    // 组卷草稿（EX2）：随时保存作答，最终提交/超时后统一评分
    bool savePaperDraft(int sessionId, int questionId, const AnswerValue &answer);
    QMap<int, AnswerValue> paperDrafts(int sessionId) const;
    bool clearPaperDrafts(int sessionId);
    // 终止/放弃未完成会话（删除会话及其草稿/组卷，不记录成绩与错题）
    bool abandonSession(int sessionId);

    // 错题本
    QList<WrongQuestionInfo> wrongQuestions() const;
    QList<int> wrongQuestionIds() const;
    bool recordWrongQuestion(int questionId, const QString &source = QString());
    bool removeWrongQuestion(int questionId);
    int wrongQuestionCount() const;
    bool updateWrongQuestionMeta(int questionId, const QString &category,
                                 const QStringList &tags);

    // 练习统计（仅已完成会话）
    StatisticsSummary statistics(int recentLimit = 20) const;

    // 导入记录
    bool recordImport(const QString &filePath, const QString &format, int pageCount,
                      int questionCount, const QString &status, const QString &message);

    // 题库 JSON 导出 / 导入（P4）
    QString exportBankJson(int bankId, QString *error = nullptr) const;
    bool importBankJson(const QString &json, int targetBankId, int *imported = nullptr,
                        int *skipped = nullptr, QString *error = nullptr);

    // 静态 JSON 编解码（供测试与插件共用）
    static QString encodeIntList(const QList<int> &values);
    static QList<int> decodeIntList(const QString &json);
    static QString encodeStringList(const QStringList &values);
    static QStringList decodeStringList(const QString &json);
    static QString encodeAnswer(const AnswerValue &answer);
    static AnswerValue decodeAnswer(const QString &json);

private:
    Database &m_db;
};

} // namespace qe
