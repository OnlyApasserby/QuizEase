#include "core/QuestionDao.h"

#include <QDateTime>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSqlError>
#include <QSqlQuery>
#include <QVariant>

namespace qe {

QuestionDao::QuestionDao(Database &db, QObject *parent)
    : QObject(parent), m_db(db)
{
}

QString QuestionDao::encodeIntList(const QList<int> &values)
{
    QJsonArray arr;
    for (int v : values)
        arr.append(v);
    return QString::fromUtf8(QJsonDocument(arr).toJson(QJsonDocument::Compact));
}

QList<int> QuestionDao::decodeIntList(const QString &json)
{
    QList<int> out;
    const QJsonArray arr = QJsonDocument::fromJson(json.toUtf8()).array();
    for (const QJsonValue &v : arr)
        out.append(v.toInt());
    return out;
}

QString QuestionDao::encodeStringList(const QStringList &values)
{
    QJsonArray arr;
    for (const QString &s : values)
        arr.append(s);
    return QString::fromUtf8(QJsonDocument(arr).toJson(QJsonDocument::Compact));
}

QStringList QuestionDao::decodeStringList(const QString &json)
{
    QStringList out;
    const QJsonArray arr = QJsonDocument::fromJson(json.toUtf8()).array();
    for (const QJsonValue &v : arr)
        out.append(v.toString());
    return out;
}

QString QuestionDao::encodeAnswer(const AnswerValue &answer)
{
    QJsonObject obj;
    QJsonArray sel;
    for (int v : answer.selected) sel.append(v);
    obj.insert(QStringLiteral("selected"), sel);
    QJsonArray blanks;
    for (const QString &s : answer.blanks) blanks.append(s);
    obj.insert(QStringLiteral("blanks"), blanks);
    obj.insert(QStringLiteral("text"), answer.text);
    return QString::fromUtf8(QJsonDocument(obj).toJson(QJsonDocument::Compact));
}

AnswerValue QuestionDao::decodeAnswer(const QString &json)
{
    AnswerValue a;
    const QJsonObject obj = QJsonDocument::fromJson(json.toUtf8()).object();
    const QJsonArray sel = obj.value(QStringLiteral("selected")).toArray();
    for (const QJsonValue &v : sel) a.selected.append(v.toInt());
    const QJsonArray blanks = obj.value(QStringLiteral("blanks")).toArray();
    for (const QJsonValue &v : blanks) a.blanks.append(v.toString());
    a.text = obj.value(QStringLiteral("text")).toString();
    return a;
}

QList<BankInfo> QuestionDao::banks() const
{
    QList<BankInfo> out;
    QSqlQuery query(m_db.database());
    if (!query.exec(QStringLiteral("SELECT id, name, description FROM question_banks ORDER BY id")))
        return out;
    while (query.next()) {
        BankInfo info;
        info.id = query.value(0).toInt();
        info.name = query.value(1).toString();
        info.description = query.value(2).toString();
        out.append(info);
    }
    return out;
}

int QuestionDao::defaultBankId() const
{
    QSqlQuery query(m_db.database());
    if (query.exec(QStringLiteral("SELECT id FROM question_banks ORDER BY id LIMIT 1")) && query.next())
        return query.value(0).toInt();
    return 1;
}

static Question rowToQuestion(const QSqlQuery &query)
{
    Question q;
    q.id = query.value("id").toInt();
    q.bankId = query.value("bank_id").toInt();
    q.type = questionTypeFromString(query.value("type").toString());
    q.stem = query.value("stem").toString();
    q.options = QuestionDao::decodeStringList(query.value("options").toString());
    q.correctOptions = QuestionDao::decodeIntList(query.value("correct_options").toString());
    q.blankAnswers = QuestionDao::decodeStringList(query.value("blank_answers").toString());
    q.referenceAnswer = query.value("reference_answer").toString();
    q.analysis = query.value("analysis").toString();
    q.score = query.value("score").toDouble();
    q.difficulty = query.value("difficulty").toInt();
    q.tags = QuestionDao::decodeStringList(query.value("tags").toString());
    q.sourceRef = query.value("source_ref").toString();
    return q;
}

QList<Question> QuestionDao::questions(int bankId, QuestionType typeFilter, bool filterByType) const
{
    QList<Question> out;
    QString sql = QStringLiteral("SELECT * FROM questions WHERE 1=1");
    if (bankId > 0)
        sql += QStringLiteral(" AND bank_id = %1").arg(bankId);
    if (filterByType)
        sql += QStringLiteral(" AND type = '%1'").arg(questionTypeToString(typeFilter));
    sql += QStringLiteral(" ORDER BY id");

    QSqlQuery query(m_db.database());
    if (!query.exec(sql))
        return out;
    while (query.next())
        out.append(rowToQuestion(query));
    return out;
}

Question QuestionDao::questionById(int id) const
{
    QSqlQuery query(m_db.database());
    query.prepare(QStringLiteral("SELECT * FROM questions WHERE id = ?"));
    query.addBindValue(id);
    if (query.exec() && query.next())
        return rowToQuestion(query);
    return Question();
}

bool QuestionDao::insertQuestion(const Question &q, int *newId, QString *error)
{
    QSqlQuery query(m_db.database());
    query.prepare(QStringLiteral(
        "INSERT INTO questions (bank_id, type, stem, options, correct_options, blank_answers, "
        "reference_answer, analysis, score, difficulty, tags, source_ref) "
        "VALUES (?,?,?,?,?,?,?,?,?,?,?,?)"));
    query.addBindValue(q.bankId > 0 ? q.bankId : defaultBankId());
    query.addBindValue(questionTypeToString(q.type));
    query.addBindValue(q.stem.isEmpty() ? QStringLiteral("") : q.stem);
    query.addBindValue(encodeStringList(q.options));
    query.addBindValue(encodeIntList(q.correctOptions));
    query.addBindValue(encodeStringList(q.blankAnswers));
    query.addBindValue(q.referenceAnswer.isEmpty() ? QStringLiteral("") : q.referenceAnswer);
    query.addBindValue(q.analysis.isEmpty() ? QStringLiteral("") : q.analysis);
    query.addBindValue(q.score);
    query.addBindValue(q.difficulty);
    query.addBindValue(encodeStringList(q.tags));
    query.addBindValue(q.sourceRef.isEmpty() ? QStringLiteral("") : q.sourceRef);
    if (!query.exec()) {
        if (error) *error = query.lastError().text();
        return false;
    }
    if (newId) *newId = query.lastInsertId().toInt();
    return true;
}

bool QuestionDao::updateQuestion(const Question &q, QString *error)
{
    QSqlQuery query(m_db.database());
    query.prepare(QStringLiteral(
        "UPDATE questions SET bank_id=?, type=?, stem=?, options=?, correct_options=?, "
        "blank_answers=?, reference_answer=?, analysis=?, score=?, difficulty=?, tags=?, "
        "source_ref=? WHERE id=?"));
    query.addBindValue(q.bankId);
    query.addBindValue(questionTypeToString(q.type));
    query.addBindValue(q.stem.isEmpty() ? QStringLiteral("") : q.stem);
    query.addBindValue(encodeStringList(q.options));
    query.addBindValue(encodeIntList(q.correctOptions));
    query.addBindValue(encodeStringList(q.blankAnswers));
    query.addBindValue(q.referenceAnswer.isEmpty() ? QStringLiteral("") : q.referenceAnswer);
    query.addBindValue(q.analysis.isEmpty() ? QStringLiteral("") : q.analysis);
    query.addBindValue(q.score);
    query.addBindValue(q.difficulty);
    query.addBindValue(encodeStringList(q.tags));
    query.addBindValue(q.sourceRef.isEmpty() ? QStringLiteral("") : q.sourceRef);
    query.addBindValue(q.id);
    if (!query.exec()) {
        if (error) *error = query.lastError().text();
        return false;
    }
    return true;
}

bool QuestionDao::deleteQuestion(int id, QString *error)
{
    QSqlQuery query(m_db.database());
    query.prepare(QStringLiteral("DELETE FROM questions WHERE id = ?"));
    query.addBindValue(id);
    if (!query.exec()) {
        if (error) *error = query.lastError().text();
        return false;
    }
    return true;
}

bool QuestionDao::insertQuestions(const QList<Question> &questions, QString *error)
{
    if (!m_db.transaction()) {
        if (error) *error = m_db.lastError();
        return false;
    }
    for (const Question &q : questions) {
        QString err;
        if (!insertQuestion(q, nullptr, &err)) {
            m_db.rollback();
            if (error) *error = err;
            return false;
        }
    }
    if (!m_db.commit()) {
        if (error) *error = m_db.lastError();
        return false;
    }
    return true;
}

bool QuestionDao::recordImport(const QString &filePath, const QString &format, int pageCount,
                               int questionCount, const QString &status, const QString &message)
{
    QSqlQuery query(m_db.database());
    query.prepare(QStringLiteral(
        "INSERT INTO import_records (file_path, file_format, page_count, question_cnt, status, message) "
        "VALUES (?,?,?,?,?,?)"));
    query.addBindValue(filePath.isEmpty() ? QStringLiteral("") : filePath);
    query.addBindValue(format.isEmpty() ? QStringLiteral("") : format);
    query.addBindValue(pageCount);
    query.addBindValue(questionCount);
    query.addBindValue(status.isEmpty() ? QStringLiteral("ok") : status);
    query.addBindValue(message.isEmpty() ? QStringLiteral("") : message);
    return query.exec();
}

int QuestionDao::startSession(int bankId)
{
    QSqlQuery query(m_db.database());
    query.prepare(QStringLiteral("INSERT INTO practice_sessions (bank_id) VALUES (?)"));
    query.addBindValue(bankId > 0 ? bankId : defaultBankId());
    if (!query.exec())
        return 0;
    return query.lastInsertId().toInt();
}

bool QuestionDao::saveAnswer(int sessionId, const Question &q, const AnswerValue &answer,
                             const GradeResult &grade)
{
    QSqlQuery query(m_db.database());
    query.prepare(QStringLiteral(
        "INSERT INTO practice_answers "
        "(session_id, question_id, answer_json, is_objective, attempted, is_correct, "
        "earned_score, max_score) VALUES (?,?,?,?,?,?,?,?)"));
    query.addBindValue(sessionId);
    query.addBindValue(q.id);
    query.addBindValue(encodeAnswer(answer));
    query.addBindValue(grade.isObjective ? 1 : 0);
    query.addBindValue(grade.attempted ? 1 : 0);
    query.addBindValue(grade.correct ? 1 : 0);
    query.addBindValue(grade.score);
    query.addBindValue(grade.maxScore);
    return query.exec();
}

PracticeSummary QuestionDao::finishSession(int sessionId, const QString &finishedAt)
{
    PracticeSummary summary;
    QSqlQuery query(m_db.database());
    query.prepare(QStringLiteral(
        "SELECT q.type, a.is_objective, a.attempted, a.is_correct, a.earned_score, a.max_score "
        "FROM practice_answers a JOIN questions q ON q.id = a.question_id "
        "WHERE a.session_id = ?"));
    query.addBindValue(sessionId);
    if (query.exec()) {
        while (query.next()) {
            ++summary.total;
            const bool objective = query.value(1).toInt() != 0;
            const bool attempted = query.value(2).toInt() != 0;
            if (objective) {
                ++summary.objectiveTotal;
                if (query.value(3).toInt() != 0) ++summary.objectiveCorrect;
                summary.earnedScore += query.value(4).toDouble();
                summary.maxScore += query.value(5).toDouble();
            } else {
                ++summary.subjectiveTotal;
                if (attempted) ++summary.subjectiveAttempted;
            }
        }
    }
    summary.score = summary.maxScore > 0.0 ? 100.0 * summary.earnedScore / summary.maxScore : 0.0;

    // 回写会话汇总
    QSqlQuery upd(m_db.database());
    upd.prepare(QStringLiteral(
        "UPDATE practice_sessions SET objective_total=?, objective_correct=?, objective_earned=?, "
        "objective_max=?, subjective_total=?, subjective_attempted=?, finished_at=? WHERE id=?"));
    upd.addBindValue(summary.objectiveTotal);
    upd.addBindValue(summary.objectiveCorrect);
    upd.addBindValue(summary.earnedScore);
    upd.addBindValue(summary.maxScore);
    upd.addBindValue(summary.subjectiveTotal);
    upd.addBindValue(summary.subjectiveAttempted);
    upd.addBindValue(finishedAt.isEmpty()
                         ? QDateTime::currentDateTime().toString(QStringLiteral("yyyy-MM-dd HH:mm:ss"))
                         : finishedAt);
    upd.addBindValue(sessionId);
    upd.exec();
    return summary;
}

} // namespace qe
