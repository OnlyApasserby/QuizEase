#include "core/QuestionLink.h"

#include <QUrlQuery>
#include <QtTest>

using namespace qe;

class LinkTest : public QObject
{
    Q_OBJECT
private slots:
    void buildsDeepSeekUrlFromQuestion()
    {
        Question q;
        q.type = QuestionType::Single;
        q.stem = QStringLiteral("下列哪一项是 Qt6 单选控件？");
        q.options = QStringList({ QStringLiteral("QRadioButton"), QStringLiteral("QCheckBox") });
        AnswerValue answer;
        answer.selected = { 1 };

        const QuestionLink link = QuestionLinkBuilder::buildForQuestion(q, &answer);
        QVERIFY2(link.isValid(), qPrintable(link.reason));
        QCOMPARE(link.url.scheme(), QStringLiteral("https"));
        QCOMPARE(link.url.host(), QStringLiteral("chat.deepseek.com"));
        QCOMPARE(link.url.path(), QStringLiteral("/"));
        QVERIFY(link.question.contains(QStringLiteral("请解答并解析")));
        QVERIFY(link.question.contains(QStringLiteral("A、QRadioButton")));
        QVERIFY(link.question.contains(QStringLiteral("我的作答：B")));

        const QUrlQuery query(link.url);
        QCOMPARE(query.queryItemValue(QStringLiteral("q"), QUrl::FullyDecoded), link.question);
        QCOMPARE(query.queryItemValue(QStringLiteral("autosend")), QStringLiteral("1"));
        QCOMPARE(query.queryItemValue(QStringLiteral("search")), QStringLiteral("1"));
        const QString encoded = QString::fromLatin1(link.url.toEncoded());
        QVERIFY(!encoded.contains(QLatin1Char(' ')));
        QVERIFY(encoded.startsWith(QStringLiteral("https://chat.deepseek.com/?")));
    }

    void encodesSpecialCharactersRoundTrip()
    {
        const QString text = QStringLiteral("a&b=c?d#e 中文 空格");
        const QuestionLink link = QuestionLinkBuilder::build(text);
        QVERIFY2(link.isValid(), qPrintable(link.reason));
        const QUrlQuery query(link.url);
        QCOMPARE(query.queryItemValue(QStringLiteral("q"), QUrl::FullyDecoded), text);
        QCOMPARE(query.queryItemValue(QStringLiteral("autosend")), QStringLiteral("1"));
        QCOMPARE(query.queryItemValue(QStringLiteral("search")), QStringLiteral("1"));
    }

    void judgeAnswerAndEmptyAndTruncation()
    {
        Question j;
        j.type = QuestionType::Judge;
        j.stem = QStringLiteral("MySQL 是关系型数据库。");
        AnswerValue answer;
        answer.selected = { 0 };
        const QuestionLink jl = QuestionLinkBuilder::buildForQuestion(j, &answer);
        QVERIFY(jl.isValid());
        QVERIFY(jl.question.contains(QStringLiteral("我的作答：正确")));

        QVERIFY(!QuestionLinkBuilder::build(QStringLiteral("   ")).isValid());
        QVERIFY(!QuestionLinkBuilder::build(QStringLiteral("")).reason.isEmpty());

        Question q;
        q.type = QuestionType::ShortAnswer;
        q.stem = QString(2000, QChar(0x9898));
        const QuestionLink longLink = QuestionLinkBuilder::buildForQuestion(q);
        QVERIFY(longLink.isValid());
        QVERIFY(longLink.question.size() <= QuestionLinkBuilder::kMaxQuestionLength);

        Question empty;
        QVERIFY(!QuestionLinkBuilder::buildForQuestion(empty).isValid());
    }
};

QTEST_MAIN(LinkTest)
#include "tst_link.moc"
