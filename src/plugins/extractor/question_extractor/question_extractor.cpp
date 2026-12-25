#include "plugins/extractor/question_extractor/question_extractor.h"

#include <QRegularExpression>
#include <QStringList>

namespace qe {

namespace {

// 题号行：1. / 1、/ 1） / (1) / 第1题，且题号后非空
const QRegularExpression &numberLineRe()
{
    static const QRegularExpression re(
        QStringLiteral("^\\s*(?:\\d{1,3}[.、．)）]|\\(\\d{1,3}\\)|第\\s*\\d{1,3}\\s*题)\\s*(\\S.*)$"));
    return re;
}

// 选项行：A. / A、/ A） / (A)
const QRegularExpression &optionLineRe()
{
    static const QRegularExpression re(
        QStringLiteral("^\\s*(?:\\(?([A-Ha-h])[.)、．])\\s*(.+)$"));
    return re;
}

// 答案/解析行
const QRegularExpression &answerLineRe()
{
    static const QRegularExpression re(
        QStringLiteral("^\\s*(参考答案|参考要点|正确答案|答案|解析|分析|说明)\\s*[:：]\\s*(.*)$"));
    return re;
}

// 判断答案词
int judgeIndex(const QString &text)
{
    const QString s = text.trimmed().toLower();
    if (s.isEmpty()) return -1;
    if (s == QStringLiteral("正确") || s == QStringLiteral("对") || s == QStringLiteral("是")
        || s == QLatin1String("t") || s == QLatin1String("true") || s == QStringLiteral("√")
        || s == QLatin1String("a") || s.startsWith(QStringLiteral("正确")))
        return 0;
    if (s == QStringLiteral("错误") || s == QStringLiteral("错") || s == QStringLiteral("否")
        || s == QLatin1String("f") || s == QLatin1String("false") || s == QStringLiteral("×")
        || s == QLatin1String("b") || s.startsWith(QStringLiteral("错误")))
        return 1;
    return -1;
}

// 从答案文本中解析选项下标（支持 "AB" / "A,B" / "A、B" / "选AC"）
QList<int> parseOptionIndices(const QString &text)
{
    QList<int> out;
    const QRegularExpression letterRe(QStringLiteral("[A-Ha-h]"));
    QRegularExpressionMatchIterator it = letterRe.globalMatch(text);
    while (it.hasNext()) {
        const int idx = it.next().captured().toUpper().at(0).unicode() - QLatin1Char('A').unicode();
        if (!out.contains(idx))
            out.append(idx);
    }
    std::sort(out.begin(), out.end());
    return out;
}

QString cleanLine(QString line)
{
    // 去掉 Markdown 强调标记，保留纯文本与 LaTeX（$...$）
    line.remove(QRegularExpression(QStringLiteral("\\*\\*(.+?)\\*\\*")));
    line.replace(QLatin1Char('*'), QLatin1Char(' '));
    return line.trimmed().simplified();
}

} // namespace

QList<QuestionCandidate> QuestionExtractorPlugin::extract(const QString &markdown,
                                                           QStringList *warnings) const
{
    QList<QuestionCandidate> result;
    const QStringList lines = markdown.split(QLatin1Char('\n'), Qt::SkipEmptyParts);

    // 按题号行切块
    struct Block { int number = 0; QStringList lines; };
    QList<Block> blocks;
    Block current;
    for (const QString &raw : lines) {
        const QString trimmed = raw.trimmed();
        QRegularExpressionMatch m = numberLineRe().match(trimmed);
        if (m.hasMatch()) {
            if (current.number > 0)
                blocks.append(current);
            current = Block();
            QString numPart = trimmed;
            numPart.remove(QRegularExpression(QStringLiteral("^\\s*第")));
            current.number = numPart.section(QRegularExpression(QStringLiteral("[.、．)）题\\s]")), 0, 0)
                                    .toInt();
            current.lines.append(m.captured(1));   // 题号后的题干首行
        } else if (current.number > 0) {
            current.lines.append(trimmed);
        }
    }
    if (current.number > 0)
        blocks.append(current);

    for (const Block &block : blocks) {
        QuestionCandidate candidate;
        QString stem;
        QStringList optionLines;
        QString answerText;
        QString analysisText;
        bool hasAnswerLabel = false;

        for (const QString &line : block.lines) {
            QRegularExpressionMatch am = answerLineRe().match(line);
            if (am.hasMatch()) {
                const QString label = am.captured(1);
                const QString value = cleanLine(am.captured(2));
                if (label == QStringLiteral("解析") || label == QStringLiteral("分析")
                    || label == QStringLiteral("说明")) {
                    analysisText = value;
                } else {
                    answerText = value;
                    hasAnswerLabel = true;
                }
                continue;
            }
            QRegularExpressionMatch om = optionLineRe().match(line);
            if (om.hasMatch()) {
                optionLines.append(line);
                continue;
            }
            if (stem.isEmpty())
                stem = cleanLine(line);
            else
                stem += QStringLiteral(" ") + cleanLine(line);
        }

        if (stem.trimmed().isEmpty()) {
            if (warnings) warnings->append(QStringLiteral("第 %1 题题干为空，已跳过").arg(block.number));
            continue;
        }
        candidate.stem = stem.trimmed();
        candidate.analysis = analysisText;

        // 选项
        for (const QString &line : optionLines) {
            QRegularExpressionMatch om = optionLineRe().match(line);
            if (om.hasMatch())
                candidate.options.append(cleanLine(om.captured(2)));
        }

        // 题型判定
        const bool hasBlank = stem.contains(QLatin1String("____"))
                              || stem.contains(QLatin1String("___"))
                              || stem.contains(QLatin1String("____"))
                              || stem.contains(QRegularExpression(QStringLiteral("\\([\\s　]{2,}\\)")));
        const bool isProof = stem.startsWith(QStringLiteral("证明"))
                             || stem.startsWith(QStringLiteral("试证明"))
                             || stem.startsWith(QStringLiteral("求证"));

        if (candidate.options.size() >= 2) {
            const QList<int> idx = parseOptionIndices(answerText);
            if (candidate.options.size() == 2
                && (candidate.options.at(0).startsWith(QStringLiteral("正确"))
                    || candidate.options.at(1).startsWith(QStringLiteral("错误")))
                && judgeIndex(answerText) >= 0) {
                candidate.type = QuestionType::Judge;
                candidate.correctOptions = { judgeIndex(answerText) };
            } else if (idx.size() > 1) {
                candidate.type = QuestionType::Multiple;
                candidate.correctOptions = idx;
            } else {
                candidate.type = QuestionType::Single;
                candidate.correctOptions = idx;
            }
        } else if (isProof) {
            candidate.type = QuestionType::Proof;
            candidate.referenceAnswer = answerText;
            candidate.score = 0.0;
        } else if (hasBlank) {
            candidate.type = QuestionType::FillBlank;
            // 多空用分号/换行分隔，每空内 "|" 表示可接受写法
            QStringList parts = answerText.split(QRegularExpression(QStringLiteral("[;；\\n]")),
                                                 Qt::SkipEmptyParts);
            for (QString &p : parts) candidate.blankAnswers.append(p.trimmed());
        } else if (hasAnswerLabel || !analysisText.isEmpty()) {
            candidate.type = QuestionType::ShortAnswer;
            candidate.referenceAnswer = answerText.isEmpty() ? analysisText : answerText;
            candidate.score = 0.0;
        } else {
            candidate.type = QuestionType::ShortAnswer;
            candidate.score = 0.0;
            if (warnings) warnings->append(QStringLiteral("第 %1 题未识别到答案，已按简答题处理，请人工校对").arg(block.number));
        }

        if (isObjective(candidate.type) && candidate.correctOptions.isEmpty()
            && candidate.blankAnswers.isEmpty()) {
            if (warnings) warnings->append(QStringLiteral("第 %1 题缺少客观题答案，请人工校对").arg(block.number));
        }
        result.append(candidate);
    }

    if (result.isEmpty() && warnings)
        warnings->append(QStringLiteral("未从文档中识别出题目，请检查文档格式或改用人工录入。"));
    return result;
}

} // namespace qe
