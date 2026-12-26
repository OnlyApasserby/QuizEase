// ============================================================================
//  e2e_mineru —— 实际链路集成测试（手动运行，不纳入 CTest 以免依赖网络）
//  用法：e2e_mineru.exe <pdf路径> [插件目录]
//  链路：加载真实 mineru_parser / question_extractor 插件
//        -> MinerU 云端解析 -> Markdown -> 规则切题 -> 输出候选题
// ============================================================================
#include "api/idocumentparser.h"
#include "api/iextractor.h"

#include <QCoreApplication>
#include <QDir>
#include <QEventLoop>
#include <QFile>
#include <QFileInfo>
#include <QPluginLoader>
#include <QTimer>
#include <QUrl>
#include <QtDebug>

using namespace qe;

namespace {
IDocumentParser *loadParser(const QString &path, QObject *&keep)
{
    QPluginLoader loader(path);
    QObject *obj = loader.instance();
    if (!obj) {
        qWarning() << "load parser failed:" << loader.errorString();
        return nullptr;
    }
    keep = obj;
    return qobject_cast<IDocumentParser *>(obj);
}

IQuestionExtractor *loadExtractor(const QString &path, QObject *&keep)
{
    QPluginLoader loader(path);
    QObject *obj = loader.instance();
    if (!obj) {
        qWarning() << "load extractor failed:" << loader.errorString();
        return nullptr;
    }
    keep = obj;
    return qobject_cast<IQuestionExtractor *>(obj);
}
} // namespace

int main(int argc, char *argv[])
{
    QCoreApplication app(argc, argv);
    if (argc < 2) {
        qWarning() << "Usage: e2e_mineru <pdf-or-md> [plugin-dir | answers-md]";
        return 2;
    }
    const QString pdfPath = QString::fromLocal8Bit(argv[1]);
    QString pluginDir = QDir(QCoreApplication::applicationDirPath())
                            .filePath(QStringLiteral("plugins"));
    QString answerMdPath;
    if (argc >= 3) {
        const QString arg2 = QString::fromLocal8Bit(argv[2]);
        if (arg2.endsWith(QLatin1String(".md"), Qt::CaseInsensitive))
            answerMdPath = arg2;
        else
            pluginDir = arg2;
    }
    // 第一个参数若以 .md 结尾，则复用已缓存的 Markdown（零配额复测抽取器）
    const bool reuseMarkdown = pdfPath.endsWith(QLatin1String(".md"), Qt::CaseInsensitive);

    QObject *parserObj = nullptr;
    QObject *extractorObj = nullptr;
    IDocumentParser *parser = reuseMarkdown ? nullptr : loadParser(QDir(pluginDir).absoluteFilePath(
                                             QStringLiteral("mineru_parser.dll")), parserObj);
    IQuestionExtractor *extractor = loadExtractor(QDir(pluginDir).absoluteFilePath(
                                                      QStringLiteral("question_extractor.dll")), extractorObj);
    if (!extractor || (!reuseMarkdown && !parser)) {
        qWarning() << "plugins not available in" << pluginDir;
        return 3;
    }

    qInfo() << "[E2E] file:" << pdfPath << "reuseMarkdown:" << reuseMarkdown;
    ParseResult parsed;
    bool ok = false;
    QString errMsg;
    if (reuseMarkdown) {
        QFile mf(pdfPath);
        if (mf.open(QIODevice::ReadOnly | QIODevice::Text)) {
            parsed.markdown = QString::fromUtf8(mf.readAll());
            parsed.format = QStringLiteral("md(cache)");
            ok = true;
        } else {
            errMsg = QStringLiteral("无法读取缓存 Markdown：%1").arg(pdfPath);
        }
    } else {
        qInfo() << "[E2E] canParse:" << parser->canParse(pdfPath);
        qInfo() << "[E2E] token set:" << !qEnvironmentVariable("MINERU_TOKEN").trimmed().isEmpty();
        QEventLoop loop;
        QTimer guard;
        guard.setSingleShot(true);
        guard.setInterval(15 * 60 * 1000);   // 15 min
        QObject::connect(&guard, &QTimer::timeout, &loop, &QEventLoop::quit);
        QObject::connect(parser, &IDocumentParser::progressChanged, &app,
                         [](int percent, const QString &stage) {
                             qInfo() << "[E2E] progress" << percent << stage;
                         });
        QObject::connect(parser, &IDocumentParser::parsed, &app,
                         [&](const ParseResult &r) { parsed = r; ok = true; loop.quit(); });
        QObject::connect(parser, &IDocumentParser::failed, &app,
                         [&](const QString &msg) { errMsg = msg; loop.quit(); });
        QObject::connect(parser, &IDocumentParser::canceled, &loop, &QEventLoop::quit);
        guard.start();
        parser->parse(pdfPath);
        if (!ok && errMsg.isEmpty())
            loop.exec();   // 同步 failed 时无需进入事件循环
        guard.stop();
    }

    if (!ok) {
        qWarning() << "[E2E] FAILED:" << (errMsg.isEmpty() ? QStringLiteral("timeout/canceled") : errMsg);
        return 1;
    }

    // 保存 Markdown 供人工核对
    const QString mdOut = QDir::temp().filePath(QStringLiteral("qe_e2e_%1.md")
        .arg(QFileInfo(pdfPath).completeBaseName()));
    QFile f(mdOut);
    if (f.open(QIODevice::WriteOnly | QIODevice::Text)) {
        f.write(parsed.markdown.toUtf8());
        f.close();
    }
    qInfo() << "[E2E] parsed OK: format=" << parsed.format
            << "pages=" << parsed.pageCount
            << "markdownChars=" << parsed.markdown.size()
            << "savedMarkdown=" << mdOut;

    QStringList warnings;
    QList<QuestionCandidate> candidates = extractor->extract(parsed.markdown, &warnings);
    qInfo() << "[E2E] extracted candidates:" << candidates.size();

    if (!answerMdPath.isEmpty()) {
        QFile af(answerMdPath);
        if (!af.open(QIODevice::ReadOnly | QIODevice::Text)) {
            qWarning() << "[E2E] cannot read answers markdown:" << answerMdPath;
            return 5;
        }
        const QString answerMarkdown = QString::fromUtf8(af.readAll());
        af.close();
        qInfo() << "[E2E] answers md:" << answerMdPath
                << "chars=" << answerMarkdown.size();
        QStringList answerWarnings;
        const QList<AnswerEntry> answers = extractor->extractAnswers(answerMarkdown,
                                                                     &answerWarnings);
        int choiceCount = 0, judgeCount = 0, subjectiveCount = 0;
        for (const AnswerEntry &e : answers) {
            if (e.section == QLatin1String("choice")) ++choiceCount;
            else if (e.section == QLatin1String("judged")) ++judgeCount;
            else ++subjectiveCount;
        }
        qInfo() << "[E2E] parsed answers:" << answers.size()
                << "(choice=" << choiceCount << "judge=" << judgeCount
                << "subjective=" << subjectiveCount << ")";
        for (const QString &w : answerWarnings)
            qWarning() << "[E2E] answer parse warning:" << w;
        candidates = extractor->mergeAnswers(candidates, answers, &warnings);
        int filledObjective = 0, filledSubjective = 0;
        for (const QuestionCandidate &c : candidates) {
            if (isObjective(c.type)) {
                if (!c.correctOptions.isEmpty() || !c.blankAnswers.isEmpty())
                    ++filledObjective;
            } else if (!c.referenceAnswer.isEmpty()) {
                ++filledSubjective;
            }
        }
        qInfo() << "[E2E] merged candidates:" << candidates.size()
                << "filledObjective=" << filledObjective
                << "filledSubjectiveRef=" << filledSubjective;
    }

    const bool mergedAnswers = !answerMdPath.isEmpty();
    for (const QString &w : warnings) {
        if (mergedAnswers
            && (w.contains(QStringLiteral("缺少客观题答案"))
                || w.contains(QStringLiteral("未识别到答案"))))
            continue;   // 合并答案后这些逐题告警已过期
        qWarning() << "[E2E] extractor warning:" << w;
    }
    for (int i = 0; i < candidates.size(); ++i) {
        const QuestionCandidate &c = candidates.at(i);
        QStringList letters;
        for (int idx : c.correctOptions)
            letters.append(QChar(QLatin1Char('A').unicode() + idx));
        qInfo().noquote() << QStringLiteral("[E2E] #%1 [%2] %3")
            .arg(i + 1).arg(questionTypeDisplayName(c.type)).arg(c.stem.left(80));
        if (!c.options.isEmpty())
            qInfo().noquote() << QStringLiteral("      options(%1): %2")
                .arg(c.options.size()).arg(c.options.join(QStringLiteral(" | ")).left(160));
        if (!letters.isEmpty())
            qInfo().noquote() << QStringLiteral("      answer: %1").arg(letters.join(QLatin1Char(',')));
        if (!c.blankAnswers.isEmpty())
            qInfo().noquote() << QStringLiteral("      blanks: %1").arg(c.blankAnswers.join(QLatin1Char(';')));
        if (!c.referenceAnswer.isEmpty())
            qInfo().noquote() << QStringLiteral("      ref: %1").arg(c.referenceAnswer.left(120));
    }
    return candidates.isEmpty() ? 4 : 0;
}
