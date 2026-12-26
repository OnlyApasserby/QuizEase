#include "api/ianswerwidget.h"
#include "api/idocumentparser.h"
#include "api/iextractor.h"

#include <QCoreApplication>
#include <QDir>
#include <QPluginLoader>
#include <QtTest>

using namespace qe;

class GradingTest : public QObject
{
    Q_OBJECT
private:
    QHash<QuestionType, IQuestionTypePlugin *> m_plugins;
    QList<QObject *> m_loaded;

private slots:
    void initTestCase()
    {
        QDir dir(QStringLiteral(QE_PLUGIN_DIR));
        QVERIFY2(dir.exists(), "plugin dir must exist");
        const QStringList files = dir.entryList(QStringList() << QStringLiteral("*.dll")
                                                              << QStringLiteral("*.so"), QDir::Files);
        for (const QString &file : files) {
            QPluginLoader loader(dir.absoluteFilePath(file));
            QObject *obj = loader.instance();
            if (!obj) { qDebug() << "load fail" << file << loader.errorString(); continue; }
            m_loaded.append(obj);
            if (auto *p = qobject_cast<IQuestionTypePlugin *>(obj))
                m_plugins.insert(p->questionType(), p);
        }
        QCOMPARE(m_plugins.size(), 6);
    }

    void cleanupTestCase()
    {
        qDeleteAll(m_loaded);
        m_loaded.clear();
    }

    void singleChoice()
    {
        Question q;
        q.type = QuestionType::Single;
        q.options = { QStringLiteral("A"), QStringLiteral("B") };
        q.correctOptions = { 1 };
        q.score = 1.0;
        QCOMPARE(m_plugins.value(QuestionType::Single)->grade(q, AnswerValue{{1}, {}, {}}).correct, true);
        QCOMPARE(m_plugins.value(QuestionType::Single)->grade(q, AnswerValue{{0}, {}, {}}).correct, false);
        QCOMPARE(m_plugins.value(QuestionType::Single)->grade(q, AnswerValue{{}, {}, {}}).attempted, false);
    }

    void multipleChoiceOrderIndependent()
    {
        Question q;
        q.type = QuestionType::Multiple;
        q.options = { QStringLiteral("A"), QStringLiteral("B"), QStringLiteral("C"), QStringLiteral("D") };
        q.correctOptions = { 0, 2 };
        q.score = 2.0;
        // 逆序也应判对（集合相等）
        GradeResult r = m_plugins.value(QuestionType::Multiple)->grade(q, AnswerValue{{2, 0}, {}, {}});
        QVERIFY(r.isObjective);
        QCOMPARE(r.correct, true);
        QCOMPARE(r.score, 2.0);
        QCOMPARE(m_plugins.value(QuestionType::Multiple)->grade(q, AnswerValue{{0}, {}, {}}).correct, false);
    }

    void judge()
    {
        Question q;
        q.type = QuestionType::Judge;
        q.options = { QStringLiteral("正确"), QStringLiteral("错误") };
        q.correctOptions = { 1 };
        q.score = 1.0;
        QCOMPARE(m_plugins.value(QuestionType::Judge)->grade(q, AnswerValue{{1}, {}, {}}).correct, true);
        QCOMPARE(m_plugins.value(QuestionType::Judge)->grade(q, AnswerValue{{0}, {}, {}}).correct, false);
    }

    void fillBlank()
    {
        Question q;
        q.type = QuestionType::FillBlank;
        q.blankAnswers = { QStringLiteral("QTextEdit|qtextedit"), QStringLiteral("QLineEdit") };
        q.score = 2.0;
        QCOMPARE(m_plugins.value(QuestionType::FillBlank)
                     ->grade(q, AnswerValue{{}, {QStringLiteral("  QTextEdit "), QStringLiteral("QLineEdit")}, {}})
                     .correct, true);
        QCOMPARE(m_plugins.value(QuestionType::FillBlank)
                     ->grade(q, AnswerValue{{}, {QStringLiteral("QLineEdit"), QStringLiteral("QLineEdit")}, {}})
                     .correct, false);
        QCOMPARE(m_plugins.value(QuestionType::FillBlank)
                     ->grade(q, AnswerValue{{}, {QStringLiteral("QTextEdit")}, {}})
                     .score, 0.0);
    }

    void allEightPluginsLoad()
    {
        QDir dir(QStringLiteral(QE_PLUGIN_DIR));
        const QStringList files = dir.entryList(QStringList() << QStringLiteral("*.dll")
                                                              << QStringLiteral("*.so"), QDir::Files);
        int qtype = 0, parser = 0, extractor = 0;
        for (const QString &file : files) {
            QPluginLoader loader(dir.absoluteFilePath(file));
            QObject *obj = loader.instance();
            if (!obj) continue;
            if (qobject_cast<IQuestionTypePlugin *>(obj)) ++qtype;
            if (qobject_cast<IDocumentParser *>(obj)) ++parser;
            if (qobject_cast<IQuestionExtractor *>(obj)) ++extractor;
        }
        QCOMPARE(qtype, 6);
        QCOMPARE(parser, 1);
        QCOMPARE(extractor, 1);
    }

    void subjectiveOnlyMarksAttempted()
    {
        Question q;
        q.type = QuestionType::ShortAnswer;
        q.score = 0.0;
        GradeResult done = m_plugins.value(QuestionType::ShortAnswer)->grade(q, AnswerValue{{}, {}, QStringLiteral("答案")});
        QCOMPARE(done.isObjective, false);
        QCOMPARE(done.attempted, true);
        QCOMPARE(done.score, 0.0);
        QCOMPARE(done.maxScore, 0.0);

        GradeResult empty = m_plugins.value(QuestionType::Proof)->grade(q, AnswerValue{{}, {}, QStringLiteral("   ")});
        QCOMPARE(empty.isObjective, false);
        QCOMPARE(empty.attempted, false);
        QCOMPARE(empty.score, 0.0);
    }

    void hasProvidedAnswerByType()
    {
        Question q;
        q.type = QuestionType::Single;
        QVERIFY(!qe::hasProvidedAnswer(q, AnswerValue{}));
        QVERIFY(qe::hasProvidedAnswer(q, AnswerValue{{0}, {}, {}}));

        q.type = QuestionType::Judge;
        QVERIFY(!qe::hasProvidedAnswer(q, AnswerValue{}));
        QVERIFY(qe::hasProvidedAnswer(q, AnswerValue{{1}, {}, {}}));

        q.type = QuestionType::FillBlank;
        QVERIFY(!qe::hasProvidedAnswer(q, AnswerValue{{}, {}, {}}));
        QVERIFY(!qe::hasProvidedAnswer(q, AnswerValue{{}, {QStringLiteral("a"), QStringLiteral("  ")}, {}}));
        QVERIFY(qe::hasProvidedAnswer(q, AnswerValue{{}, {QStringLiteral(" a "), QStringLiteral("b")}, {}}));

        q.type = QuestionType::ShortAnswer;
        QVERIFY(!qe::hasProvidedAnswer(q, AnswerValue{{}, {}, QStringLiteral("   ")}));
        QVERIFY(qe::hasProvidedAnswer(q, AnswerValue{{}, {}, QStringLiteral("作答")}));
    }
};

QTEST_MAIN(GradingTest)
#include "tst_grading.moc"
