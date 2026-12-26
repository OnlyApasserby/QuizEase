#include "core/QuestionDao.h"

#include <QDateTime>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSet>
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

namespace {
QString escapeLike(QString text)
{
    text.replace(QStringLiteral("\\"), QStringLiteral("\\\\"));
    text.replace(QStringLiteral("%"), QStringLiteral("\\%"));
    text.replace(QStringLiteral("_"), QStringLiteral("\\_"));
    return text;
}
} // namespace

QList<BankInfo> QuestionDao::banks() const
{
    QList<BankInfo> out;
    QSqlQuery query(m_db.database());
    if (!query.exec(QStringLiteral(
            "SELECT b.id, b.name, b.description, "
            "(SELECT COUNT(*) FROM questions q WHERE q.bank_id = b.id) "
            "FROM question_banks b ORDER BY b.id")))
        return out;
    while (query.next()) {
        BankInfo info;
        info.id = query.value(0).toInt();
        info.name = query.value(1).toString();
        info.description = query.value(2).toString();
        info.questionCount = query.value(3).toInt();
        out.append(info);
    }
    return out;
}

QList<BankInfo> QuestionDao::searchBanks(const QString &keyword) const
{
    const QString trimmed = keyword.trimmed();
    if (trimmed.isEmpty())
        return banks();
    QList<BankInfo> out;
    QSqlQuery query(m_db.database());
    query.prepare(QStringLiteral(
        "SELECT b.id, b.name, b.description, "
        "(SELECT COUNT(*) FROM questions q WHERE q.bank_id = b.id) "
        "FROM question_banks b WHERE b.name LIKE ? ESCAPE '\\' "
        "OR b.description LIKE ? ESCAPE '\\' ORDER BY b.id"));
    const QString pattern = QStringLiteral("%%1%").arg(escapeLike(trimmed));
    query.addBindValue(pattern);
    query.addBindValue(pattern);
    if (!query.exec())
        return out;
    while (query.next()) {
        BankInfo info;
        info.id = query.value(0).toInt();
        info.name = query.value(1).toString();
        info.description = query.value(2).toString();
        info.questionCount = query.value(3).toInt();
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

int QuestionDao::addBank(const QString &name, const QString &description, QString *error)
{
    const QString trimmedName = name.trimmed();
    if (trimmedName.isEmpty()) {
        if (error) *error = QStringLiteral("题库名称不能为空");
        return 0;
    }
    QSqlQuery exists(m_db.database());
    exists.prepare(QStringLiteral("SELECT id FROM question_banks WHERE name = ?"));
    exists.addBindValue(trimmedName);
    if (exists.exec() && exists.next()) {
        if (error) *error = QStringLiteral("题库名称已存在：%1").arg(trimmedName);
        return 0;
    }
    QSqlQuery query(m_db.database());
    query.prepare(QStringLiteral("INSERT INTO question_banks (name, description) VALUES (?, ?)"));
    query.addBindValue(trimmedName);
    query.addBindValue(description.trimmed().isEmpty() ? QStringLiteral("") : description.trimmed());
    if (!query.exec()) {
        if (error) *error = query.lastError().text();
        return 0;
    }
    return query.lastInsertId().toInt();
}

bool QuestionDao::updateBank(int id, const QString &name, const QString &description, QString *error)
{
    const QString trimmedName = name.trimmed();
    if (id <= 0) {
        if (error) *error = QStringLiteral("无效的题库 ID");
        return false;
    }
    if (trimmedName.isEmpty()) {
        if (error) *error = QStringLiteral("题库名称不能为空");
        return false;
    }
    QSqlQuery exists(m_db.database());
    exists.prepare(QStringLiteral("SELECT id FROM question_banks WHERE name = ? AND id <> ?"));
    exists.addBindValue(trimmedName);
    exists.addBindValue(id);
    if (exists.exec() && exists.next()) {
        if (error) *error = QStringLiteral("题库名称已存在：%1").arg(trimmedName);
        return false;
    }
    QSqlQuery query(m_db.database());
    query.prepare(QStringLiteral("UPDATE question_banks SET name = ?, description = ? WHERE id = ?"));
    query.addBindValue(trimmedName);
    query.addBindValue(description.trimmed().isEmpty() ? QStringLiteral("") : description.trimmed());
    query.addBindValue(id);
    if (!query.exec()) {
        if (error) *error = query.lastError().text();
        return false;
    }
    if (query.numRowsAffected() <= 0) {
        if (error) *error = QStringLiteral("题库不存在：%1").arg(id);
        return false;
    }
    return true;
}

bool QuestionDao::deleteBank(int id, QString *error)
{
    if (id <= 0) {
        if (error) *error = QStringLiteral("无效的题库 ID");
        return false;
    }
    QSqlQuery countQ(m_db.database());
    if (countQ.exec(QStringLiteral("SELECT COUNT(*) FROM question_banks")) && countQ.next()
        && countQ.value(0).toInt() <= 1) {
        if (error) *error = QStringLiteral("至少需要保留一个题库，无法删除最后一个题库");
        return false;
    }
    QSqlQuery query(m_db.database());
    query.prepare(QStringLiteral("DELETE FROM question_banks WHERE id = ?"));
    query.addBindValue(id);
    if (!query.exec()) {
        if (error) *error = query.lastError().text();
        return false;
    }
    if (query.numRowsAffected() <= 0) {
        if (error) *error = QStringLiteral("题库不存在：%1").arg(id);
        return false;
    }
    return true;
}

int QuestionDao::questionCountInBank(int bankId) const
{
    QSqlQuery query(m_db.database());
    query.prepare(QStringLiteral("SELECT COUNT(*) FROM questions WHERE bank_id = ?"));
    query.addBindValue(bankId > 0 ? bankId : defaultBankId());
    if (query.exec() && query.next())
        return query.value(0).toInt();
    return 0;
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

QList<Question> QuestionDao::searchQuestions(int bankId, const QString &keyword,
                                             QuestionType typeFilter, bool filterByType) const
{
    const QString trimmed = keyword.trimmed();
    if (trimmed.isEmpty())
        return questions(bankId, typeFilter, filterByType);

    QList<Question> out;
    const int targetBank = bankId > 0 ? bankId : defaultBankId();
    QString sql = QStringLiteral("SELECT * FROM questions WHERE bank_id = ?");
    if (filterByType)
        sql += QStringLiteral(" AND type = ?");
    sql += QStringLiteral(
        " AND (stem LIKE ? ESCAPE '\\' OR options LIKE ? ESCAPE '\\' "
        "OR reference_answer LIKE ? ESCAPE '\\' OR analysis LIKE ? ESCAPE '\\' "
        "OR blank_answers LIKE ? ESCAPE '\\' OR tags LIKE ? ESCAPE '\\' "
        "OR source_ref LIKE ? ESCAPE '\\') ORDER BY id");

    QSqlQuery query(m_db.database());
    query.prepare(sql);
    query.addBindValue(targetBank);
    if (filterByType)
        query.addBindValue(questionTypeToString(typeFilter));
    const QString pattern = QStringLiteral("%%1%").arg(escapeLike(trimmed));
    for (int i = 0; i < 7; ++i)
        query.addBindValue(pattern);
    if (!query.exec())
        return out;
    while (query.next())
        out.append(rowToQuestion(query));
    return out;
}

QList<Question> QuestionDao::sampleQuestions(int bankId, QuestionType type, int count) const
{
    QList<Question> out;
    if (count <= 0)
        return out;
    const int targetBank = bankId > 0 ? bankId : defaultBankId();
    QSqlQuery query(m_db.database());
    query.prepare(QStringLiteral(
        "SELECT * FROM questions WHERE bank_id = ? AND type = ? ORDER BY RANDOM() LIMIT ?"));
    query.addBindValue(targetBank);
    query.addBindValue(questionTypeToString(type));
    query.addBindValue(count);
    if (!query.exec())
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

QString QuestionDao::exportBankJson(int bankId, QString *error) const
{
    const int targetBank = bankId > 0 ? bankId : defaultBankId();
    QString bankName = QStringLiteral("默认题库");
    QString bankDescription;
    bool foundBank = false;
    for (const BankInfo &b : banks()) {
        if (b.id == targetBank) {
            bankName = b.name;
            bankDescription = b.description;
            foundBank = true;
            break;
        }
    }
    if (!foundBank) {
        if (error) *error = QStringLiteral("题库不存在：%1").arg(targetBank);
        return QString();
    }

    QJsonObject bankObj;
    bankObj.insert(QStringLiteral("name"), bankName);
    bankObj.insert(QStringLiteral("description"), bankDescription);

    QJsonArray arr;
    for (const Question &q : questions(targetBank)) {
        QJsonObject o;
        o.insert(QStringLiteral("type"), questionTypeToString(q.type));
        o.insert(QStringLiteral("stem"), q.stem);
        o.insert(QStringLiteral("options"), QJsonArray::fromStringList(q.options));
        QJsonArray correct;
        for (int idx : q.correctOptions) correct.append(idx);
        o.insert(QStringLiteral("correctOptions"), correct);
        o.insert(QStringLiteral("blankAnswers"), QJsonArray::fromStringList(q.blankAnswers));
        o.insert(QStringLiteral("referenceAnswer"), q.referenceAnswer);
        o.insert(QStringLiteral("analysis"), q.analysis);
        o.insert(QStringLiteral("score"), q.score);
        o.insert(QStringLiteral("difficulty"), q.difficulty);
        o.insert(QStringLiteral("tags"), QJsonArray::fromStringList(q.tags));
        o.insert(QStringLiteral("sourceRef"), q.sourceRef);
        arr.append(o);
    }

    QJsonObject root;
    root.insert(QStringLiteral("format"), QStringLiteral("quizease-bank"));
    root.insert(QStringLiteral("version"), 1);
    root.insert(QStringLiteral("bank"), bankObj);
    root.insert(QStringLiteral("questions"), arr);
    return QString::fromUtf8(QJsonDocument(root).toJson(QJsonDocument::Indented));
}

bool QuestionDao::importBankJson(const QString &json, int targetBankId, int *imported,
                                 int *skipped, QString *error)
{
    if (imported) *imported = 0;
    if (skipped) *skipped = 0;
    QJsonParseError parseError;
    const QJsonDocument doc = QJsonDocument::fromJson(json.toUtf8(), &parseError);
    if (parseError.error != QJsonParseError::NoError) {
        if (error) *error = QStringLiteral("JSON 解析失败：%1").arg(parseError.errorString());
        return false;
    }

    QJsonArray arr;
    if (doc.isObject()) {
        const QJsonObject root = doc.object();
        const QString format = root.value(QStringLiteral("format")).toString();
        if (!format.isEmpty() && format != QLatin1String("quizease-bank")) {
            if (error) *error = QStringLiteral("不支持的题库格式：%1").arg(format);
            return false;
        }
        const int version = root.value(QStringLiteral("version")).toInt(1);
        if (version > 1) {
            if (error) *error = QStringLiteral("不支持的题库文件版本：%1").arg(version);
            return false;
        }
        const QJsonValue qv = root.value(QStringLiteral("questions"));
        if (!qv.isArray()) {
            if (error) *error = QStringLiteral("题库文件缺少 questions 数组");
            return false;
        }
        arr = qv.toArray();
    } else if (doc.isArray()) {
        arr = doc.array();
    } else {
        if (error) *error = QStringLiteral("题库文件根节点必须是对象或数组");
        return false;
    }
    if (arr.isEmpty()) {
        if (error) *error = QStringLiteral("题库文件中没有题目");
        return false;
    }

    const int bank = targetBankId > 0 ? targetBankId : defaultBankId();
    QSet<QString> existing;
    for (const Question &q : questions(bank))
        existing.insert(questionTypeToString(q.type) + QChar(0x1f) + q.stem.trimmed());

    if (!m_db.transaction()) {
        if (error) *error = m_db.lastError();
        return false;
    }

    int okCount = 0;
    int skipCount = 0;
    for (const QJsonValue &v : arr) {
        if (!v.isObject()) {
            ++skipCount;
            continue;
        }
        const QJsonObject o = v.toObject();
        const QString typeText = o.value(QStringLiteral("type")).toString().trimmed().toLower();
        static const QStringList validTypes = {
            QStringLiteral("single"), QStringLiteral("multiple"), QStringLiteral("judge"),
            QStringLiteral("fillblank"), QStringLiteral("shortanswer"), QStringLiteral("proof")
        };
        if (!validTypes.contains(typeText)) {
            ++skipCount;
            continue;
        }
        Question q;
        q.bankId = bank;
        q.type = questionTypeFromString(typeText);
        q.stem = o.value(QStringLiteral("stem")).toString().trimmed();
        if (q.stem.isEmpty()) {
            ++skipCount;
            continue;
        }
        for (const QJsonValue &ov : o.value(QStringLiteral("options")).toArray())
            q.options.append(ov.toString());
        for (const QJsonValue &cv : o.value(QStringLiteral("correctOptions")).toArray())
            q.correctOptions.append(cv.toInt(-1));
        q.blankAnswers.clear();
        for (const QJsonValue &bv : o.value(QStringLiteral("blankAnswers")).toArray())
            q.blankAnswers.append(bv.toString());
        q.referenceAnswer = o.value(QStringLiteral("referenceAnswer")).toString();
        q.analysis = o.value(QStringLiteral("analysis")).toString();
        q.score = o.value(QStringLiteral("score")).toDouble(1.0);
        q.difficulty = o.value(QStringLiteral("difficulty")).toInt(0);
        for (const QJsonValue &tv : o.value(QStringLiteral("tags")).toArray())
            q.tags.append(tv.toString());
        q.sourceRef = o.value(QStringLiteral("sourceRef")).toString();

        bool invalid = false;
        for (int idx : q.correctOptions) {
            if (idx < 0 || idx >= q.options.size()) {
                invalid = true;
                break;
            }
        }
        if (invalid) {
            ++skipCount;
            continue;
        }
        if ((q.type == QuestionType::Judge) && q.options.size() < 2)
            q.options = QStringList{ QStringLiteral("正确"), QStringLiteral("错误") };

        const QString key = questionTypeToString(q.type) + QChar(0x1f) + q.stem;
        if (existing.contains(key)) {
            ++skipCount;
            continue;
        }
        QString insertError;
        if (!insertQuestion(q, nullptr, &insertError)) {
            m_db.rollback();
            if (error) *error = insertError;
            return false;
        }
        existing.insert(key);
        ++okCount;
    }

    if (!m_db.commit()) {
        if (error) *error = m_db.lastError();
        return false;
    }
    if (imported) *imported = okCount;
    if (skipped) *skipped = skipCount;
    return true;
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

int QuestionDao::activeSession(int bankId) const
{
    QSqlQuery query(m_db.database());
    query.prepare(QStringLiteral(
        "SELECT id FROM practice_sessions WHERE bank_id = ? AND finished_at IS NULL "
        "ORDER BY id DESC LIMIT 1"));
    query.addBindValue(bankId > 0 ? bankId : defaultBankId());
    if (query.exec() && query.next())
        return query.value(0).toInt();
    return 0;
}

int QuestionDao::startOrResumeSession(int bankId)
{
    const int id = activeSession(bankId);
    return id > 0 ? id : startSession(bankId);
}

QList<SessionRecord> QuestionDao::sessionRecords(int sessionId) const
{
    QList<SessionRecord> out;
    QSqlQuery query(m_db.database());
    query.prepare(QStringLiteral(
        "SELECT a.question_id, a.answer_json, a.is_objective, a.attempted, a.is_correct, "
        "a.earned_score, a.max_score, COALESCE(s.level, -1) "
        "FROM practice_answers a "
        "LEFT JOIN subjective_assessments s "
        "  ON s.session_id = a.session_id AND s.question_id = a.question_id "
        "WHERE a.session_id = ? ORDER BY a.id"));
    query.addBindValue(sessionId);
    if (!query.exec())
        return out;
    while (query.next()) {
        SessionRecord rec;
        rec.questionId = query.value(0).toInt();
        rec.answer = decodeAnswer(query.value(1).toString());
        rec.grade.isObjective = query.value(2).toInt() != 0;
        rec.grade.attempted = query.value(3).toInt() != 0;
        rec.grade.correct = query.value(4).toInt() != 0;
        rec.grade.score = query.value(5).toDouble();
        rec.grade.maxScore = query.value(6).toDouble();
        if (rec.grade.isObjective)
            rec.grade.feedback = rec.grade.correct ? QStringLiteral("正确") : QStringLiteral("错误");
        else
            rec.grade = GradeResult::subjective(rec.grade.attempted);
        rec.selfAssessment = query.value(7).toInt();
        out.append(rec);
    }
    return out;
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

bool QuestionDao::saveSelfAssessment(int sessionId, int questionId, int level)
{
    if (sessionId <= 0 || questionId <= 0)
        return false;
    QSqlQuery query(m_db.database());
    query.prepare(QStringLiteral(
        "INSERT INTO subjective_assessments (session_id, question_id, level, updated_at) "
        "VALUES (?, ?, ?, datetime('now', 'localtime')) "
        "ON CONFLICT(session_id, question_id) DO UPDATE SET "
        "level = excluded.level, updated_at = excluded.updated_at"));
    query.addBindValue(sessionId);
    query.addBindValue(questionId);
    query.addBindValue(level);
    return query.exec();
}

bool QuestionDao::saveLastQuestion(int sessionId, int questionId)
{
    if (sessionId <= 0)
        return false;
    QSqlQuery query(m_db.database());
    query.prepare(QStringLiteral(
        "INSERT INTO session_state (session_id, last_question_id, updated_at) "
        "VALUES (?, ?, datetime('now', 'localtime')) "
        "ON CONFLICT(session_id) DO UPDATE SET "
        "last_question_id = excluded.last_question_id, updated_at = excluded.updated_at"));
    query.addBindValue(sessionId);
    query.addBindValue(questionId);
    return query.exec();
}

int QuestionDao::lastQuestion(int sessionId) const
{
    if (sessionId <= 0)
        return 0;
    QSqlQuery query(m_db.database());
    query.prepare(QStringLiteral("SELECT last_question_id FROM session_state WHERE session_id = ?"));
    query.addBindValue(sessionId);
    if (query.exec() && query.next())
        return query.value(0).toInt();
    return 0;
}

bool QuestionDao::saveSessionPaper(int sessionId, const QString &title,
                                   const QList<int> &questionIds, int timeLimitSeconds)
{
    if (sessionId <= 0)
        return false;
    QSqlQuery query(m_db.database());
    query.prepare(QStringLiteral(
        "INSERT INTO session_papers (session_id, title, question_ids, time_limit_seconds, started_at, created_at) "
        "VALUES (?, ?, ?, ?, datetime('now', 'localtime'), datetime('now', 'localtime')) "
        "ON CONFLICT(session_id) DO UPDATE SET title = excluded.title, "
        "question_ids = excluded.question_ids, time_limit_seconds = excluded.time_limit_seconds"));
    query.addBindValue(sessionId);
    query.addBindValue(title.trimmed());
    query.addBindValue(encodeIntList(questionIds));
    query.addBindValue(qMax(0, timeLimitSeconds));
    return query.exec();
}

QString QuestionDao::sessionPaperTitle(int sessionId) const
{
    if (sessionId <= 0)
        return QString();
    QSqlQuery query(m_db.database());
    query.prepare(QStringLiteral("SELECT title FROM session_papers WHERE session_id = ?"));
    query.addBindValue(sessionId);
    if (query.exec() && query.next())
        return query.value(0).toString();
    return QString();
}

QList<int> QuestionDao::sessionPaperQuestionIds(int sessionId) const
{
    if (sessionId <= 0)
        return QList<int>();
    QSqlQuery query(m_db.database());
    query.prepare(QStringLiteral("SELECT question_ids FROM session_papers WHERE session_id = ?"));
    query.addBindValue(sessionId);
    if (query.exec() && query.next())
        return decodeIntList(query.value(0).toString());
    return QList<int>();
}

int QuestionDao::sessionPaperTimeLimit(int sessionId) const
{
    if (sessionId <= 0)
        return 0;
    QSqlQuery query(m_db.database());
    query.prepare(QStringLiteral("SELECT time_limit_seconds FROM session_papers WHERE session_id = ?"));
    query.addBindValue(sessionId);
    if (query.exec() && query.next())
        return query.value(0).toInt();
    return 0;
}

QString QuestionDao::sessionPaperStartedAt(int sessionId) const
{
    if (sessionId <= 0)
        return QString();
    QSqlQuery query(m_db.database());
    query.prepare(QStringLiteral("SELECT started_at FROM session_papers WHERE session_id = ?"));
    query.addBindValue(sessionId);
    if (query.exec() && query.next())
        return query.value(0).toString();
    return QString();
}

bool QuestionDao::clearSessionPaper(int sessionId)
{
    QSqlQuery query(m_db.database());
    query.prepare(QStringLiteral("DELETE FROM session_papers WHERE session_id = ?"));
    query.addBindValue(sessionId);
    return query.exec();
}

bool QuestionDao::savePaperDraft(int sessionId, int questionId, const AnswerValue &answer)
{
    if (sessionId <= 0 || questionId <= 0)
        return false;
    QSqlQuery query(m_db.database());
    query.prepare(QStringLiteral(
        "INSERT INTO paper_drafts (session_id, question_id, answer_json, updated_at) "
        "VALUES (?, ?, ?, datetime('now', 'localtime')) "
        "ON CONFLICT(session_id, question_id) DO UPDATE SET "
        "answer_json = excluded.answer_json, updated_at = excluded.updated_at"));
    query.addBindValue(sessionId);
    query.addBindValue(questionId);
    query.addBindValue(encodeAnswer(answer));
    return query.exec();
}

QMap<int, AnswerValue> QuestionDao::paperDrafts(int sessionId) const
{
    QMap<int, AnswerValue> out;
    if (sessionId <= 0)
        return out;
    QSqlQuery query(m_db.database());
    query.prepare(QStringLiteral(
        "SELECT question_id, answer_json FROM paper_drafts WHERE session_id = ?"));
    query.addBindValue(sessionId);
    if (!query.exec())
        return out;
    while (query.next())
        out.insert(query.value(0).toInt(), decodeAnswer(query.value(1).toString()));
    return out;
}

bool QuestionDao::clearPaperDrafts(int sessionId)
{
    QSqlQuery query(m_db.database());
    query.prepare(QStringLiteral("DELETE FROM paper_drafts WHERE session_id = ?"));
    query.addBindValue(sessionId);
    return query.exec();
}

bool QuestionDao::abandonSession(int sessionId)
{
    if (sessionId <= 0)
        return false;
    QSqlQuery query(m_db.database());
    query.prepare(QStringLiteral(
        "DELETE FROM practice_sessions WHERE id = ? AND finished_at IS NULL"));
    query.addBindValue(sessionId);
    return query.exec() && query.numRowsAffected() > 0;
}

QList<WrongQuestionInfo> QuestionDao::wrongQuestions() const
{
    QList<WrongQuestionInfo> out;
    QSqlQuery query(m_db.database());
    if (!query.exec(QStringLiteral(
            "SELECT question_id, wrong_count, source, last_wrong_at, category, tags "
            "FROM wrong_questions ORDER BY last_wrong_at DESC, id DESC")))
        return out;
    while (query.next()) {
        WrongQuestionInfo info;
        info.questionId = query.value(0).toInt();
        info.wrongCount = query.value(1).toInt();
        info.source = query.value(2).toString();
        info.lastWrongAt = query.value(3).toString();
        info.category = query.value(4).toString().trimmed();
        if (info.category.isEmpty())
            info.category = QStringLiteral("未分类");
        info.tags = decodeStringList(query.value(5).toString());
        out.append(info);
    }
    return out;
}

QList<int> QuestionDao::wrongQuestionIds() const
{
    QList<int> ids;
    const QList<WrongQuestionInfo> infos = wrongQuestions();
    for (const WrongQuestionInfo &info : infos)
        ids.append(info.questionId);
    return ids;
}

bool QuestionDao::recordWrongQuestion(int questionId, const QString &source)
{
    if (questionId <= 0)
        return false;
    const QString src = source.trimmed().isEmpty() ? QStringLiteral("practice") : source.trimmed();
    QSqlQuery query(m_db.database());
    query.prepare(QStringLiteral(
        "INSERT INTO wrong_questions (question_id, wrong_count, source, last_wrong_at) "
        "VALUES (?, 1, ?, datetime('now', 'localtime')) "
        "ON CONFLICT(question_id) DO UPDATE SET "
        "wrong_count = wrong_count + 1, source = excluded.source, "
        "last_wrong_at = excluded.last_wrong_at"));
    query.addBindValue(questionId);
    query.addBindValue(src);
    return query.exec();
}

bool QuestionDao::removeWrongQuestion(int questionId)
{
    QSqlQuery query(m_db.database());
    query.prepare(QStringLiteral("DELETE FROM wrong_questions WHERE question_id = ?"));
    query.addBindValue(questionId);
    return query.exec();
}

int QuestionDao::wrongQuestionCount() const
{
    QSqlQuery query(m_db.database());
    if (query.exec(QStringLiteral("SELECT COUNT(*) FROM wrong_questions")) && query.next())
        return query.value(0).toInt();
    return 0;
}

bool QuestionDao::updateWrongQuestionMeta(int questionId, const QString &category,
                                          const QStringList &tags)
{
    if (questionId <= 0)
        return false;
    const QString cat = category.trimmed().isEmpty() ? QStringLiteral("未分类") : category.trimmed();
    QStringList cleaned;
    for (const QString &tag : tags) {
        const QString t = tag.trimmed();
        if (!t.isEmpty() && !cleaned.contains(t))
            cleaned.append(t);
    }
    QSqlQuery query(m_db.database());
    query.prepare(QStringLiteral(
        "UPDATE wrong_questions SET category = ?, tags = ? WHERE question_id = ?"));
    query.addBindValue(cat);
    query.addBindValue(encodeStringList(cleaned));
    query.addBindValue(questionId);
    if (!query.exec())
        return false;
    if (query.numRowsAffected() <= 0) {
        QSqlQuery check(m_db.database());
        check.prepare(QStringLiteral("SELECT COUNT(*) FROM wrong_questions WHERE question_id = ?"));
        check.addBindValue(questionId);
        return check.exec() && check.next() && check.value(0).toInt() > 0;
    }
    return true;
}

StatisticsSummary QuestionDao::statistics(int recentLimit) const
{
    StatisticsSummary s;
    QSqlQuery agg(m_db.database());
    if (agg.exec(QStringLiteral(
            "SELECT COUNT(*), COALESCE(SUM(objective_total),0), "
            "COALESCE(SUM(objective_correct),0), COALESCE(SUM(objective_earned),0), "
            "COALESCE(SUM(objective_max),0), COALESCE(SUM(subjective_total),0), "
            "COALESCE(SUM(subjective_attempted),0) FROM practice_sessions "
            "WHERE finished_at IS NOT NULL"))
        && agg.next()) {
        s.sessionCount = agg.value(0).toInt();
        s.objectiveTotal = agg.value(1).toInt();
        s.objectiveCorrect = agg.value(2).toInt();
        s.earnedScore = agg.value(3).toDouble();
        s.maxScore = agg.value(4).toDouble();
        s.subjectiveTotal = agg.value(5).toInt();
        s.subjectiveAttempted = agg.value(6).toInt();
        s.scorePercent = s.maxScore > 0.0 ? 100.0 * s.earnedScore / s.maxScore : 0.0;
    }

    QSqlQuery selfQ(m_db.database());
    if (selfQ.exec(QStringLiteral(
            "SELECT a.level, COUNT(*) FROM subjective_assessments a "
            "JOIN practice_sessions p ON p.id = a.session_id "
            "WHERE p.finished_at IS NOT NULL GROUP BY a.level"))) {
        while (selfQ.next()) {
            const int level = selfQ.value(0).toInt();
            const int count = selfQ.value(1).toInt();
            if (level == 2) s.selfMastered = count;
            else if (level == 1) s.selfPartial = count;
            else s.selfWeak = count;
        }
    }
    s.wrongQuestionCount = wrongQuestionCount();

    QSqlQuery recent(m_db.database());
    recent.prepare(QStringLiteral(
        "SELECT id, bank_id, COALESCE(created_at,''), COALESCE(finished_at,''), "
        "objective_total, objective_correct, objective_earned, objective_max, "
        "subjective_total, subjective_attempted FROM practice_sessions "
        "WHERE finished_at IS NOT NULL ORDER BY id DESC LIMIT ?"));
    recent.addBindValue(recentLimit > 0 ? recentLimit : 20);
    if (recent.exec()) {
        while (recent.next()) {
            SessionStatistics st;
            st.sessionId = recent.value(0).toInt();
            st.bankId = recent.value(1).toInt();
            st.createdAt = recent.value(2).toString();
            st.finishedAt = recent.value(3).toString();
            st.objectiveTotal = recent.value(4).toInt();
            st.objectiveCorrect = recent.value(5).toInt();
            st.earnedScore = recent.value(6).toDouble();
            st.maxScore = recent.value(7).toDouble();
            st.subjectiveTotal = recent.value(8).toInt();
            st.subjectiveAttempted = recent.value(9).toInt();
            st.scorePercent = st.maxScore > 0.0 ? 100.0 * st.earnedScore / st.maxScore : 0.0;
            s.recentSessions.append(st);
        }
    }
    return s;
}

} // namespace qe
