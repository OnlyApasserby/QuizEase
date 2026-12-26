#include "api/iextractor.h"

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QPluginLoader>
#include <QtTest>

using namespace qe;

class ExtractorTest : public QObject
{
    Q_OBJECT
private:
    IQuestionExtractor *m_extractor = nullptr;
    QObject *m_instance = nullptr;

private slots:
    void initTestCase()
    {
        QDir dir(QStringLiteral(QE_PLUGIN_DIR));
        const QString path = dir.absoluteFilePath(
#ifdef Q_OS_WIN
            QStringLiteral("question_extractor.dll")
#else
            QStringLiteral("libquestion_extractor.so")
#endif
        );
        QVERIFY2(QFileInfo::exists(path), qPrintable(path));
        QPluginLoader loader(path);
        m_instance = loader.instance();
        QVERIFY2(m_instance, qPrintable(loader.errorString()));
        m_extractor = qobject_cast<IQuestionExtractor *>(m_instance);
        QVERIFY(m_extractor != nullptr);
    }

    void cleanupTestCase()
    {
        delete m_instance;
        m_instance = nullptr;
    }

    void extractsSixTypes()
    {
        const QString markdown = QStringLiteral(R"(
1. 下列哪一项是 Qt6 单选控件？
A. QRadioButton
B. QCheckBox
C. QLineEdit
D. QTextEdit
答案：A
解析：QRadioButton 互斥。

2. 哪些是文本输入控件？
A. QLineEdit
B. QTextEdit
C. QRadioButton
答案：AB

3. QCheckBox 适合互斥单选。
A. 正确
B. 错误
答案：错误

4. 单行输入是 ____，多行是 ____。
答案：QLineEdit;QTextEdit

5. 简述插件化架构的意义。
参考答案：宿主只依赖契约，插件运行期加载。

6. 证明：偶数平方为偶数。
参考答案：设 n=2k，则 n^2=4k^2=2(2k^2)。
)");
        QStringList warnings;
        const QList<QuestionCandidate> list = m_extractor->extract(markdown, &warnings);
        QCOMPARE(list.size(), 6);

        QCOMPARE(list.at(0).type, QuestionType::Single);
        QCOMPARE(list.at(0).options.size(), 4);
        QCOMPARE(list.at(0).correctOptions, QList<int>({0}));
        QVERIFY(list.at(0).analysis.contains(QStringLiteral("QRadioButton")));

        QCOMPARE(list.at(1).type, QuestionType::Multiple);
        QCOMPARE(list.at(1).correctOptions, QList<int>({0, 1}));

        QCOMPARE(list.at(2).type, QuestionType::Judge);
        QCOMPARE(list.at(2).correctOptions, QList<int>({1}));

        QCOMPARE(list.at(3).type, QuestionType::FillBlank);
        QCOMPARE(list.at(3).blankAnswers, QStringList({QStringLiteral("QLineEdit"), QStringLiteral("QTextEdit")}));

        QCOMPARE(list.at(4).type, QuestionType::ShortAnswer);
        QVERIFY(list.at(4).referenceAnswer.contains(QStringLiteral("契约")));
        QCOMPARE(list.at(4).score, 0.0);

        QCOMPARE(list.at(5).type, QuestionType::Proof);
        QVERIFY(list.at(5).referenceAnswer.contains(QStringLiteral("2k")));
        QCOMPARE(list.at(5).score, 0.0);
    }

    void answerTableAndMergeByNumber()
    {
        const QString exam = QStringLiteral(R"(
## 一、选择题
1、索引的主要作用是（ ）
A、加快查询
B、占用空间
C、保证唯一
D、维护数据
2、以下可以多选的是（ ）
A、甲
B、乙
C、丙
## 二、判断题
1、MySQL 是关系型数据库。
2、DELETE 可以删除表结构。
## 三、综合查询题
1、查询学生表中的全部记录。
)");
        QStringList warnings;
        QList<QuestionCandidate> candidates = m_extractor->extract(exam, &warnings);
        QCOMPARE(candidates.size(), 5);
        QCOMPARE(candidates.at(0).section, QStringLiteral("choice"));
        QCOMPARE(candidates.at(0).number, 1);
        QCOMPARE(candidates.at(2).section, QStringLiteral("judged"));
        QCOMPARE(candidates.at(2).type, QuestionType::Judge);
        QCOMPARE(candidates.at(4).section, QStringLiteral("subjective"));

        const QString answers = QStringLiteral(R"(
# 参考答案
## 一、选择题
<table><tr><td rowspan=1 colspan=1>题号</td><td rowspan=1 colspan=1>答案</td><td rowspan=1 colspan=1>题号</td><td rowspan=1 colspan=1>答案</td></tr><tr><td rowspan=1 colspan=1>1</td><td rowspan=1 colspan=1>C</td><td rowspan=1 colspan=1>2</td><td rowspan=1 colspan=1>AB</td></tr></table>
## 二、判断题
<table><tr><td colspan="1" rowspan="1">题号</td><td colspan="1" rowspan="1">1</td><td colspan="1" rowspan="1">2</td></tr><tr><td colspan="1" rowspan="1">答案</td><td colspan="1" rowspan="1">T</td><td colspan="1" rowspan="1">F</td></tr></table>
## 三、综合查询题
<table><tr><td>1、SELECT * FROM 学生表;</td></tr></table>
)");
        QStringList answerWarnings;
        const QList<AnswerEntry> parsed = m_extractor->extractAnswers(answers, &answerWarnings);
        QCOMPARE(parsed.size(), 5);
        int choice = 0, judge = 0, subjective = 0;
        for (const AnswerEntry &e : parsed) {
            if (e.section == QLatin1String("choice")) ++choice;
            else if (e.section == QLatin1String("judged")) ++judge;
            else if (e.section == QLatin1String("subjective")) ++subjective;
        }
        QCOMPARE(choice, 2);
        QCOMPARE(judge, 2);
        QCOMPARE(subjective, 1);

        QStringList mergeWarnings;
        candidates = m_extractor->mergeAnswers(candidates, parsed, &mergeWarnings);
        QCOMPARE(candidates.size(), 5);
        QCOMPARE(candidates.at(0).type, QuestionType::Single);
        QCOMPARE(candidates.at(0).correctOptions, QList<int>({2}));
        QCOMPARE(candidates.at(1).type, QuestionType::Multiple);
        QCOMPARE(candidates.at(1).correctOptions, QList<int>({0, 1}));
        QCOMPARE(candidates.at(2).type, QuestionType::Judge);
        QCOMPARE(candidates.at(2).correctOptions, QList<int>({0}));
        QCOMPARE(candidates.at(3).type, QuestionType::Judge);
        QCOMPARE(candidates.at(3).correctOptions, QList<int>({1}));
        QCOMPARE(candidates.at(4).type, QuestionType::ShortAnswer);
        QVERIFY(candidates.at(4).referenceAnswer.contains(QStringLiteral("SELECT")));
        QCOMPARE(candidates.at(4).score, 0.0);
        QVERIFY(!mergeWarnings.isEmpty());
    }

    void splitsGluedQuestionAndOptionContinuation()
    {
        const QString markdown = QStringLiteral(R"(
10、第一题题干是什么？
A、选项甲
B、选项乙
续行内容
C、选项丙
D、选项丁
11、第二题题干？结果的全部值12、第三题题干？
A、甲
B、乙
C、丙
D、丁
)");
        QStringList warnings;
        const QList<QuestionCandidate> list = m_extractor->extract(markdown, &warnings);
        QCOMPARE(list.size(), 3);
        QCOMPARE(list.at(0).number, 10);
        QCOMPARE(list.at(0).options.size(), 4);
        QVERIFY(list.at(0).options.at(1).contains(QStringLiteral("续行内容")));
        QCOMPARE(list.at(1).number, 11);
        QVERIFY(!list.at(1).stem.contains(QStringLiteral("12、")));
        QCOMPARE(list.at(2).number, 12);
        QVERIFY(list.at(2).stem.startsWith(QStringLiteral("第三题")));
    }
};

QTEST_MAIN(ExtractorTest)
#include "tst_extractor.moc"
