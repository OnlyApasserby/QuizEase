#include "core/Database.h"
#include "core/QuestionDao.h"

#include <QTemporaryDir>
#include <QtTest>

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
};

QTEST_MAIN(DatabaseTest)
#include "tst_database.moc"
