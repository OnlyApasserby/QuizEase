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
};

QTEST_MAIN(ExtractorTest)
#include "tst_extractor.moc"
