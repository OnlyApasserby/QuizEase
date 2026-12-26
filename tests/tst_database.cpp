#include "core/Database.h"
#include "core/PaperTemplates.h"
#include "core/QuestionDao.h"

#include <QSqlQuery>
#include <QTemporaryDir>
#include <QtTest>

using namespace qe;

class DatabaseTest : public QObject
{
    Q_OBJECT
private:
    QTemporaryDir m_dir;
    qe::Database *m_db = nullptr;
    qe::QuestionDao *m_dao = nullptr;

private slots:
    void init()
    {
        m_db = new qe::Database;
        QVERIFY(m_db->open(m_dir.filePath(QStringLiteral("test.db")), QStringLiteral("qe_test")));
        QString err;
        QVERIFY2(m_db->ensureSchema(&err), qPrintable(err));
        QVERIFY2(m_db->seedIfEmpty(&err), qPrintable(err));
        m_dao = new qe::QuestionDao(*m_db);
    }

    void cleanup()
    {
        delete m_dao;
        m_dao = nullptr;
        m_db->close();
        delete m_db;
        m_db = nullptr;
    }

    void seedCoversSixTypes()
    {
        const QList<qe::Question> qs = m_dao->questions();
        QCOMPARE(qs.size(), 6);
        QSet<int> types;
        for (const qe::Question &q : qs)
            types.insert(static_cast<int>(q.type));
        QCOMPARE(types.size(), 6);
    }

    void jsonRoundTrip()
    {
        const qe::Question q = m_dao->questions().first();
        QCOMPARE(qe::QuestionDao::encodeIntList(q.correctOptions), QStringLiteral("[0]"));
        QCOMPARE(qe::QuestionDao::decodeIntList(QStringLiteral("[0,2]")), QList<int>({0, 2}));
        QCOMPARE(qe::QuestionDao::decodeStringList(QStringLiteral("[\"a\",\"b\"]")),
                 QStringList({QStringLiteral("a"), QStringLiteral("b")}));
        qe::AnswerValue a{{1, 3}, {QStringLiteral("x"), QStringLiteral("y")}, QStringLiteral("text")};
        qe::AnswerValue b = qe::QuestionDao::decodeAnswer(qe::QuestionDao::encodeAnswer(a));
        QCOMPARE(b.selected, a.selected);
        QCOMPARE(b.blanks, a.blanks);
        QCOMPARE(b.text, a.text);
    }

    void sessionSummaryOnlyObjectiveScore()
    {
        const QList<qe::Question> qs = m_dao->questions();
        const int session = m_dao->startSession(m_dao->defaultBankId());
        QVERIFY(session > 0);
        int objectiveCount = 0, subjectiveCount = 0;
        for (const qe::Question &q : qs) {
            qe::AnswerValue ans;
            qe::GradeResult g;
            if (qe::isObjective(q.type)) {
                ++objectiveCount;
                ans.selected = q.correctOptions;
                g.isObjective = true;
                g.attempted = true;
                g.correct = true;
                g.score = q.score;
                g.maxScore = q.score;
            } else {
                ++subjectiveCount;
                ans.text = QStringLiteral("已作答内容");
                g = qe::GradeResult::subjective(true);
            }
            QVERIFY(m_dao->saveAnswer(session, q, ans, g));
        }
        const qe::PracticeSummary s = m_dao->finishSession(session);
        QCOMPARE(s.total, 6);
        QCOMPARE(s.objectiveTotal, objectiveCount);
        QCOMPARE(s.objectiveCorrect, objectiveCount);
        QCOMPARE(s.subjectiveTotal, subjectiveCount);
        QCOMPARE(s.subjectiveAttempted, subjectiveCount);
        QCOMPARE(s.score, 100.0);
    }

    void insertAndDelete()
    {
        qe::Question q;
        q.bankId = m_dao->defaultBankId();
        q.type = qe::QuestionType::Single;
        q.stem = QStringLiteral("测试题");
        q.options = QStringList({QStringLiteral("A"), QStringLiteral("B")});
        q.correctOptions = {0};
        int id = 0;
        QString err;
        QVERIFY2(m_dao->insertQuestion(q, &id, &err), qPrintable(err));
        QVERIFY(id > 0);
        QCOMPARE(m_dao->questionById(id).stem, QStringLiteral("测试题"));
        QVERIFY(m_dao->deleteQuestion(id, &err));
        QCOMPARE(m_dao->questionById(id).id, 0);
    }

    void wrongBookRecordsAndIncrements()
    {
        const int before = m_dao->wrongQuestionCount();
        QVERIFY(m_dao->recordWrongQuestion(1, QStringLiteral("practice")));
        QVERIFY(m_dao->recordWrongQuestion(1, QStringLiteral("practice")));
        QCOMPARE(m_dao->wrongQuestionCount(), before + 1);
        const QList<qe::WrongQuestionInfo> infos = m_dao->wrongQuestions();
        bool found = false;
        for (const qe::WrongQuestionInfo &info : infos) {
            if (info.questionId == 1) {
                found = true;
                QVERIFY(info.wrongCount >= 2);
            }
        }
        QVERIFY(found);
        QVERIFY(m_dao->removeWrongQuestion(1));
        QCOMPARE(m_dao->wrongQuestionCount(), before);
    }

    void sessionResumeAndSelfAssessment()
    {
        const int bankId = m_dao->defaultBankId();
        const int sessionId = m_dao->startOrResumeSession(bankId);
        QVERIFY(sessionId > 0);
        QCOMPARE(m_dao->startOrResumeSession(bankId), sessionId);   // 未完成会话应恢复

        const qe::Question q = m_dao->questionById(5);
        QVERIFY(!qe::isObjective(q.type));
        qe::AnswerValue ans;
        ans.text = QStringLiteral("我的简答作答");
        const qe::GradeResult g = qe::GradeResult::subjective(true);
        QVERIFY(m_dao->saveAnswer(sessionId, q, ans, g));
        QVERIFY(m_dao->saveSelfAssessment(sessionId, q.id, 2));
        QVERIFY(m_dao->saveLastQuestion(sessionId, q.id));

        const QList<qe::SessionRecord> records = m_dao->sessionRecords(sessionId);
        QCOMPARE(records.size(), 1);
        QCOMPARE(records.first().questionId, q.id);
        QCOMPARE(records.first().answer.text, QStringLiteral("我的简答作答"));
        QVERIFY(!records.first().grade.isObjective);
        QVERIFY(records.first().grade.attempted);
        QCOMPARE(records.first().selfAssessment, 2);
        QCOMPARE(m_dao->lastQuestion(sessionId), q.id);

        m_dao->finishSession(sessionId);
        QCOMPARE(m_dao->activeSession(bankId), 0);
        const int nextSession = m_dao->startOrResumeSession(bankId);
        QVERIFY(nextSession > 0);
        QVERIFY(nextSession != sessionId);
        QVERIFY(m_dao->sessionRecords(nextSession).isEmpty());
    }

    void statisticsAggregates()
    {
        const qe::StatisticsSummary before = m_dao->statistics();
        const int sessionId = m_dao->startSession(m_dao->defaultBankId());
        QVERIFY(sessionId > 0);

        const qe::Question single = m_dao->questionById(1);
        qe::AnswerValue ans;
        ans.selected = single.correctOptions;
        qe::GradeResult g;
        g.isObjective = true;
        g.attempted = true;
        g.correct = true;
        g.score = single.score;
        g.maxScore = single.score;
        QVERIFY(m_dao->saveAnswer(sessionId, single, ans, g));

        const qe::Question subj = m_dao->questionById(5);
        qe::AnswerValue subAns;
        subAns.text = QStringLiteral("作答");
        QVERIFY(m_dao->saveAnswer(sessionId, subj, subAns, qe::GradeResult::subjective(true)));
        QVERIFY(m_dao->saveSelfAssessment(sessionId, subj.id, 1));
        QVERIFY(m_dao->recordWrongQuestion(2, QStringLiteral("practice")));
        m_dao->finishSession(sessionId);

        const qe::StatisticsSummary after = m_dao->statistics();
        QCOMPARE(after.sessionCount, before.sessionCount + 1);
        QCOMPARE(after.objectiveTotal, before.objectiveTotal + 1);
        QCOMPARE(after.objectiveCorrect, before.objectiveCorrect + 1);
        QCOMPARE(after.subjectiveTotal, before.subjectiveTotal + 1);
        QCOMPARE(after.subjectiveAttempted, before.subjectiveAttempted + 1);
        QCOMPARE(after.selfPartial, before.selfPartial + 1);
        QCOMPARE(after.wrongQuestionCount, before.wrongQuestionCount + 1);
        QVERIFY(!after.recentSessions.isEmpty());
        QCOMPARE(after.recentSessions.first().sessionId, sessionId);
        QVERIFY(m_dao->removeWrongQuestion(2));
    }

    void bankJsonExportImportRoundTrip()
    {
        const int bankId = m_dao->defaultBankId();
        const int beforeCount = m_dao->questions(bankId).size();

        qe::Question q;
        q.bankId = bankId;
        q.type = qe::QuestionType::FillBlank;
        q.stem = QStringLiteral("导出导入往返唯一题 ____");
        q.blankAnswers = QStringList({ QStringLiteral("答案A|a") });
        q.analysis = QStringLiteral("往返解析");
        q.score = 2.5;
        q.difficulty = 2;
        q.tags = QStringList({ QStringLiteral("导入导出"), QStringLiteral("JSON") });
        q.sourceRef = QStringLiteral("unit-test");
        int newId = 0;
        QString err;
        QVERIFY2(m_dao->insertQuestion(q, &newId, &err), qPrintable(err));
        QVERIFY(newId > 0);

        const QString json = m_dao->exportBankJson(bankId, &err);
        QVERIFY2(!json.isEmpty(), qPrintable(err));
        QVERIFY(json.contains(QStringLiteral("quizease-bank")));
        QVERIFY(m_dao->deleteQuestion(newId, &err));

        int imported = 0, skipped = 0;
        QVERIFY2(m_dao->importBankJson(json, bankId, &imported, &skipped, &err), qPrintable(err));
        QCOMPARE(imported, 1);
        QCOMPARE(skipped, beforeCount);

        int importedId = 0;
        for (const qe::Question &item : m_dao->questions(bankId)) {
            if (item.stem == q.stem) {
                importedId = item.id;
                QCOMPARE(item.type, qe::QuestionType::FillBlank);
                QCOMPARE(item.blankAnswers, q.blankAnswers);
                QCOMPARE(item.analysis, q.analysis);
                QCOMPARE(item.score, q.score);
                QCOMPARE(item.difficulty, q.difficulty);
                QCOMPARE(item.tags, q.tags);
                QCOMPARE(item.sourceRef, q.sourceRef);
            }
        }
        QVERIFY(importedId > 0);

        // 重复导入应全部跳过
        int importedAgain = 0, skippedAgain = 0;
        QVERIFY(m_dao->importBankJson(json, bankId, &importedAgain, &skippedAgain, &err));
        QCOMPARE(importedAgain, 0);
        QCOMPARE(skippedAgain, beforeCount + 1);

        // 非法 JSON 与错误格式
        int dummy = 0;
        QVERIFY(!m_dao->importBankJson(QStringLiteral("{bad json"), bankId, &dummy, &skipped, &err));
        QVERIFY(!err.isEmpty());
        QVERIFY(!m_dao->importBankJson(QStringLiteral("{\"format\":\"other\",\"questions\":[]}"),
                                       bankId, &dummy, &skipped, &err));
        QVERIFY(m_dao->deleteQuestion(importedId, &err));
    }

    void bankCrudAndSearch()
    {
        const int baseline = m_dao->banks().size();
        QString err;
        const int id = m_dao->addBank(QStringLiteral("EX1 测试题库"), QStringLiteral("用于 CRUD 与搜索"), &err);
        QVERIFY2(id > 0, qPrintable(err));
        QCOMPARE(m_dao->banks().size(), baseline + 1);
        QCOMPARE(m_dao->addBank(QStringLiteral("EX1 测试题库"), QString(), &err), 0);
        QVERIFY(!err.isEmpty());

        QVERIFY2(m_dao->updateBank(id, QStringLiteral("EX1 测试题库（已修改）"),
                                   QStringLiteral("更新后的描述"), &err), qPrintable(err));
        QCOMPARE(m_dao->searchBanks(QStringLiteral("已修改")).size(), 1);
        QCOMPARE(m_dao->searchBanks(QStringLiteral("更新后的描述")).size(), 1);
        QCOMPARE(m_dao->searchBanks(QStringLiteral("不存在关键词")).size(), 0);
        QCOMPARE(m_dao->questionCountInBank(id), 0);

        Question q;
        q.bankId = id;
        q.type = QuestionType::Single;
        q.stem = QStringLiteral("新题库中的题目");
        q.options = QStringList({ QStringLiteral("A"), QStringLiteral("B") });
        q.correctOptions = { 0 };
        int qid = 0;
        QVERIFY2(m_dao->insertQuestion(q, &qid, &err), qPrintable(err));
        QCOMPARE(m_dao->questionCountInBank(id), 1);

        QVERIFY2(m_dao->deleteBank(id, &err), qPrintable(err));
        QCOMPARE(m_dao->banks().size(), baseline);
        QCOMPARE(m_dao->questionById(qid).id, 0);   // 级联删除题目

        // 至少保留一个题库
        const QList<BankInfo> remain = m_dao->banks();
        QVERIFY(!remain.isEmpty());
        QVERIFY(!m_dao->deleteBank(remain.first().id, &err));
        QVERIFY(err.contains(QStringLiteral("至少")));
    }

    void searchAndSampleQuestions()
    {
        const int bank = m_dao->defaultBankId();
        Question q;
        q.bankId = bank;
        q.type = QuestionType::FillBlank;
        q.stem = QStringLiteral("EX1 唯一检索词为 紫藤萝 的填空题 ____");
        q.blankAnswers = QStringList({ QStringLiteral("紫藤萝") });
        q.tags = QStringList({ QStringLiteral("检索标签") });
        int qid = 0;
        QString err;
        QVERIFY2(m_dao->insertQuestion(q, &qid, &err), qPrintable(err));

        QList<Question> found = m_dao->searchQuestions(bank, QStringLiteral("紫藤萝"));
        QCOMPARE(found.size(), 1);
        QCOMPARE(found.first().id, qid);
        found = m_dao->searchQuestions(bank, QStringLiteral("检索标签"));
        QCOMPARE(found.size(), 1);
        QCOMPARE(found.first().id, qid);
        found = m_dao->searchQuestions(bank, QStringLiteral("绝对不存在的词XYZ"), QuestionType::FillBlank, true);
        QVERIFY(found.isEmpty());

        const QList<Question> sampled = m_dao->sampleQuestions(bank, QuestionType::FillBlank, 100);
        QVERIFY(!sampled.isEmpty());
        QVERIFY(sampled.size() <= m_dao->questions(bank, QuestionType::FillBlank, true).size());
        for (const Question &item : sampled)
            QCOMPARE(item.type, QuestionType::FillBlank);
        QVERIFY(m_dao->sampleQuestions(bank, QuestionType::FillBlank, 0).isEmpty());

        QVERIFY(m_dao->deleteQuestion(qid, &err));
    }

    void paperSessionAndWrongBookMeta()
    {
        const int bank = m_dao->defaultBankId();
        const int sessionId = m_dao->startSession(bank);
        QVERIFY(sessionId > 0);
        const QList<int> ids = { 1, 2, 3 };
        QVERIFY(m_dao->saveSessionPaper(sessionId, QStringLiteral("综合练习卷"), ids, 1800));
        QCOMPARE(m_dao->sessionPaperTitle(sessionId), QStringLiteral("综合练习卷"));
        QCOMPARE(m_dao->sessionPaperQuestionIds(sessionId), ids);
        QCOMPARE(m_dao->sessionPaperTimeLimit(sessionId), 1800);
        QVERIFY(!m_dao->sessionPaperStartedAt(sessionId).isEmpty());

        AnswerValue draft;
        draft.selected = { 1 };
        QVERIFY(m_dao->savePaperDraft(sessionId, 1, draft));
        QMap<int, AnswerValue> drafts = m_dao->paperDrafts(sessionId);
        QCOMPARE(drafts.size(), 1);
        QCOMPARE(drafts.value(1).selected, QList<int>({ 1 }));
        QVERIFY(m_dao->savePaperDraft(sessionId, 1, AnswerValue{{0}, {}, {}}));
        QCOMPARE(m_dao->paperDrafts(sessionId).value(1).selected, QList<int>({ 0 }));
        QVERIFY(m_dao->clearPaperDrafts(sessionId));
        QVERIFY(m_dao->paperDrafts(sessionId).isEmpty());

        QVERIFY(m_dao->clearSessionPaper(sessionId));
        QVERIFY(m_dao->sessionPaperQuestionIds(sessionId).isEmpty());
        m_dao->finishSession(sessionId);

        // 终止组卷会话：删除未完成会话及组卷/草稿，不影响成绩与会话统计
        const StatisticsSummary before = m_dao->statistics();
        const int wrongBefore = m_dao->wrongQuestionCount();
        const int abandoned = m_dao->startSession(bank);
        QVERIFY(abandoned > 0);
        QVERIFY(m_dao->saveSessionPaper(abandoned, QStringLiteral("待终止组卷"), { 1, 2 }, 600));
        QVERIFY(m_dao->savePaperDraft(abandoned, 1, AnswerValue{{ 1 }, {}, {}}));
        QVERIFY(m_dao->abandonSession(abandoned));
        QVERIFY(!m_dao->abandonSession(abandoned));   // 已删除
        QVERIFY(m_dao->activeSession(bank) != abandoned);
        QVERIFY(m_dao->sessionPaperQuestionIds(abandoned).isEmpty());
        QVERIFY(m_dao->paperDrafts(abandoned).isEmpty());
        QCOMPARE(m_dao->statistics().sessionCount, before.sessionCount);
        QCOMPARE(m_dao->wrongQuestionCount(), wrongBefore);

        QVERIFY(m_dao->recordWrongQuestion(3, QStringLiteral("practice")));
        QVERIFY(m_dao->updateWrongQuestionMeta(3, QStringLiteral("概念不清"),
                                               QStringList({ QStringLiteral("SQL"), QStringLiteral("索引"),
                                                             QStringLiteral("SQL") })));
        bool found = false;
        for (const WrongQuestionInfo &info : m_dao->wrongQuestions()) {
            if (info.questionId == 3) {
                found = true;
                QCOMPARE(info.category, QStringLiteral("概念不清"));
                QCOMPARE(info.tags, QStringList({ QStringLiteral("SQL"), QStringLiteral("索引") }));
            }
        }
        QVERIFY(found);
        // 空分类归一为「未分类」，空标签清空
        QVERIFY(m_dao->updateWrongQuestionMeta(3, QString(), QStringList()));
        for (const WrongQuestionInfo &info : m_dao->wrongQuestions()) {
            if (info.questionId == 3) {
                QCOMPARE(info.category, QStringLiteral("未分类"));
                QVERIFY(info.tags.isEmpty());
            }
        }
        QVERIFY(m_dao->removeWrongQuestion(3));
    }

    void paperTemplatesAndLegacyMigration()
    {
        const QList<PaperTemplate> templates = builtinPaperTemplates();
        QVERIFY(templates.size() >= 4);
        for (const PaperTemplate &t : templates) {
            QVERIFY(!t.name.isEmpty());
            QVERIFY(!t.items.isEmpty());
            for (const PaperTemplateItem &item : t.items)
                QVERIFY(item.count > 0);
        }

        // 模拟旧版数据库：wrong_questions 缺少 category/tags 列，ensureSchema 应增量补列
        QTemporaryDir dir;
        Database legacy;
        QVERIFY(legacy.open(dir.filePath(QStringLiteral("legacy.db")), QStringLiteral("qe_legacy")));
        QVERIFY(legacy.executeScript(QStringLiteral(
            "CREATE TABLE wrong_questions ("
            "id INTEGER PRIMARY KEY AUTOINCREMENT, "
            "question_id INTEGER NOT NULL UNIQUE, "
            "wrong_count INTEGER NOT NULL DEFAULT 1, "
            "source TEXT NOT NULL DEFAULT 'practice', "
            "last_wrong_at TEXT NOT NULL DEFAULT '')")));
        QVERIFY(legacy.executeScript(QStringLiteral(
            "CREATE TABLE session_papers ("
            "session_id INTEGER PRIMARY KEY, "
            "title TEXT NOT NULL DEFAULT '', "
            "question_ids TEXT NOT NULL DEFAULT '[]', "
            "created_at TEXT NOT NULL DEFAULT '')")));
        QString err;
        QVERIFY2(legacy.ensureSchema(&err), qPrintable(err));
        bool hasCategory = false, hasTags = false;
        QSqlQuery info(legacy.database());
        QVERIFY(info.exec(QStringLiteral("PRAGMA table_info(wrong_questions)")));
        while (info.next()) {
            const QString col = info.value(1).toString();
            if (col == QLatin1String("category")) hasCategory = true;
            if (col == QLatin1String("tags")) hasTags = true;
        }
        QVERIFY(hasCategory);
        QVERIFY(hasTags);
        bool hasTimeLimit = false, hasStartedAt = false;
        QVERIFY(info.exec(QStringLiteral("PRAGMA table_info(session_papers)")));
        while (info.next()) {
            const QString col = info.value(1).toString();
            if (col == QLatin1String("time_limit_seconds")) hasTimeLimit = true;
            if (col == QLatin1String("started_at")) hasStartedAt = true;
        }
        QVERIFY(hasTimeLimit);
        QVERIFY(hasStartedAt);
        legacy.close();
    }
};

QTEST_MAIN(DatabaseTest)
#include "tst_database.moc"
