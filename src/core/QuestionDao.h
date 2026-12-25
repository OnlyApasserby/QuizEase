#pragma once
// ============================================================================
//  QuestionDao —— 题库与练习记录的数据访问层
//  职责：只负责 SQL 与「行 <-> POCO」转换，UI / 插件不直接触碰 QSqlDatabase。
// ============================================================================
#include "api/qe_types.h"
#include "core/Database.h"

#include <QList>
#include <QObject>
#include <QStringList>

namespace qe {

struct BankInfo {
    int id = 0;
    QString name;
    QString description;
};

class QuestionDao : public QObject
{
    Q_OBJECT
public:
    explicit QuestionDao(Database &db, QObject *parent = nullptr);

    QList<BankInfo> banks() const;
    int defaultBankId() const;

    QList<Question> questions(int bankId = 0, QuestionType typeFilter = QuestionType::Single,
                              bool filterByType = false) const;
    Question questionById(int id) const;
    bool insertQuestion(const Question &q, int *newId = nullptr, QString *error = nullptr);
    bool updateQuestion(const Question &q, QString *error = nullptr);
    bool deleteQuestion(int id, QString *error = nullptr);
    bool insertQuestions(const QList<Question> &questions, QString *error = nullptr);

    // 练习会话
    int startSession(int bankId);
    bool saveAnswer(int sessionId, const Question &q, const AnswerValue &answer,
                    const GradeResult &grade);
    PracticeSummary finishSession(int sessionId, const QString &finishedAt = QString());

    // 导入记录
    bool recordImport(const QString &filePath, const QString &format, int pageCount,
                      int questionCount, const QString &status, const QString &message);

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
