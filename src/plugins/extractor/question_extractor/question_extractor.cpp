#include "plugins/extractor/question_extractor/question_extractor.h"

#include <QHash>
#include <QRegularExpression>
#include <QSet>
#include <QStringList>

#include <algorithm>

namespace qe {

namespace {

// 题号行：1. / 1、/ 1） / (1) / 第1题，且题号后非空
const QRegularExpression &numberLineRe()
{
    static const QRegularExpression re(
        QStringLiteral("^\\s*(?:\\d{1,3}[.、．)）]|\\(\\d{1,3}\\)|第\\s*\\d{1,3}\\s*题)\\s*(\\S.*)$"));
    return re;
}

// 选项行：A. / A、/ A） / (A) / （A）
const QRegularExpression &optionLineRe()
{
    static const QRegularExpression re(
        QStringLiteral("^\\s*(?:\\(|（)?\\s*([A-Ha-h])\\s*[.)、．）]\\s*(.+)$"));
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

QString unescapeMarkdown(QString line)
{
    // MinerU 会对 * _ # 等做反斜杠转义，先还原为纯文本（避免把 \* 当成强调标记）
    for (const QString &esc : { QStringLiteral("\\*"), QStringLiteral("\\_"),
                                QStringLiteral("\\#"), QStringLiteral("\\["),
                                QStringLiteral("\\]"), QStringLiteral("\\)"),
                                QStringLiteral("\\ ") }) {
        line.replace(esc, esc.right(1));
    }
    return line;
}

QString cleanLine(QString line)
{
    line = unescapeMarkdown(line);
    // 去掉 Markdown 强调标记，保留纯文本与 LaTeX（$...$）
    line.remove(QRegularExpression(QStringLiteral("\\*\\*(.+?)\\*\\*")));
    return line.trimmed().simplified();
}

QString decodeHtmlEntities(QString text)
{
    static const QRegularExpression entityRe(QStringLiteral("&(#x[0-9a-fA-F]+|#\\d+|[a-zA-Z]+);"));
    QString out;
    int last = 0;
    QRegularExpressionMatchIterator it = entityRe.globalMatch(text);
    while (it.hasNext()) {
        const QRegularExpressionMatch m = it.next();
        out += text.mid(last, m.capturedStart() - last);
        const QString body = m.captured(1);
        if (body.startsWith(QLatin1Char('#'))) {
            bool ok = false;
            const uint code = body.startsWith(QLatin1String("#x"), Qt::CaseInsensitive)
                                  ? body.mid(2).toUInt(&ok, 16)
                                  : body.mid(1).toUInt(&ok, 10);
            if (ok && code > 0)
                out += QString::fromUcs4(&code, 1);
            else
                out += m.captured(0);
        } else if (body.compare(QLatin1String("amp"), Qt::CaseInsensitive) == 0) {
            out += QLatin1Char('&');
        } else if (body.compare(QLatin1String("lt"), Qt::CaseInsensitive) == 0) {
            out += QLatin1Char('<');
        } else if (body.compare(QLatin1String("gt"), Qt::CaseInsensitive) == 0) {
            out += QLatin1Char('>');
        } else if (body.compare(QLatin1String("quot"), Qt::CaseInsensitive) == 0) {
            out += QLatin1Char('"');
        } else if (body.compare(QLatin1String("apos"), Qt::CaseInsensitive) == 0) {
            out += QLatin1Char('\'');
        } else if (body.compare(QLatin1String("nbsp"), Qt::CaseInsensitive) == 0) {
            out += QLatin1Char(' ');
        } else {
            out += m.captured(0);
        }
        last = m.capturedEnd();
    }
    out += text.mid(last);
    return out;
}

QString stripHtmlToText(QString html)
{
    html.replace(QRegularExpression(QStringLiteral("<br\\s*/?>"), QRegularExpression::CaseInsensitiveOption),
                 QStringLiteral("\n"));
    html.replace(QRegularExpression(QStringLiteral("</(?:td|th)>"), QRegularExpression::CaseInsensitiveOption),
                 QStringLiteral(" "));
    html.remove(QRegularExpression(QStringLiteral("<[^>]+>"), QRegularExpression::DotMatchesEverythingOption));
    return decodeHtmlEntities(html);
}

// 分节分类：把「一、选择题 / 二、判断题 / 三、综合查询题」等归一为稳定的分类键，
// 用于跨文档按「分节 + 题号」匹配（各分节题号都会重新从 1 开始）。
QString canonicalSectionKeyword(const QString &text)
{
    if (text.contains(QStringLiteral("综合查询题")) || text.contains(QStringLiteral("查询题"))
        || text.contains(QStringLiteral("操作题")) || text.contains(QStringLiteral("应用题"))
        || text.contains(QStringLiteral("计算题")) || text.contains(QStringLiteral("简答题"))
        || text.contains(QStringLiteral("证明题"))) {
        return QStringLiteral("subjective");
    }
    if (text.contains(QStringLiteral("选择题")) || text.contains(QStringLiteral("单选题"))
        || text.contains(QStringLiteral("多选题"))) {
        return QStringLiteral("choice");
    }
    if (text.contains(QStringLiteral("判断题")))
        return QStringLiteral("judged");
    if (text.contains(QStringLiteral("填空题")))
        return QStringLiteral("fillblank");
    return QString();
}

// 识别分节标题行（Markdown 标题 / 中文序号标题 / MinerU 生成的分节表格）
QString detectSectionLine(const QString &rawLine)
{
    const QString line = rawLine.trimmed();
    if (line.isEmpty())
        return QString();
    if (QRegularExpression(QStringLiteral("^\\s*\\d{1,3}\\s*[.、．)）]")).match(line).hasMatch())
        return QString();

    const QString plain = stripHtmlToText(line).simplified();
    static const QRegularExpression cnHeadingRe(
        QStringLiteral("^\\s*(?:#{1,6}\\s*)?[一二三四五六七八九十]+\\s*[、.．)]\\s*(.+)$"));
    const QRegularExpressionMatch cm = cnHeadingRe.match(plain);
    if (cm.hasMatch())
        return canonicalSectionKeyword(cm.captured(1));

    if ((line.contains(QLatin1String("<table"), Qt::CaseInsensitive) || line.startsWith(QLatin1Char('#')))
        && plain.size() <= 120
        && (plain.contains(QStringLiteral("、")) || line.startsWith(QLatin1Char('#')))) {
        return canonicalSectionKeyword(plain);
    }
    return QString();
}

// 把 MinerU 紧凑排版中挤在同一行的选项/题号断成独立行：
//   例 "...（ ）A、空间索引B、全文索引C、非空索引D、唯一索引4、下列..."
// 断行后再按题号切块，避免把选项与答案误并入题干或把下一题吞进上一题。
QString normalizeLayout(const QString &markdown)
{
    QString text = markdown;
    // 统一 Markdown 硬换行（行尾两空格 + 换行）
    text.replace(QRegularExpression(QStringLiteral(" {2,}\\n")), QStringLiteral("\n"));
    // 在中文顿号/全角点选项标记前断行（A、B、C、D、）。
    // 保护 SQL 关键字尾字母 + 顿号（如 "DELETE、UPDATE" 中的 "E、"）不被误拆：
    // 把这类位置临时替换成占位符，断行后再还原。
    static const QRegularExpression sqlListRe(
        QStringLiteral("\\b(DELETE|UPDATE|INSERT|SELECT|FROM|WHERE|GROUP|ORDER|HAVING|LIMIT|"
                       "CREATE|ALTER|DROP|TABLE|JOIN|UNION|VALUES|SET|AND|OR|NOT|NULL|IN|IS|"
                       "COUNT|SUM|AVG|MAX|MIN|ASC|DESC|DISTINCT|DEFAULT|UNIQUE|PRIMARY|"
                       "FOREIGN|KEY|CASCADE|RESTRICT|ACTION|INDEX|VIEW|DATABASE)\\s*[、．]"));
    QStringList protectedSql;
    QString rebuilt;
    int lastPos = 0;
    QRegularExpressionMatchIterator it = sqlListRe.globalMatch(text);
    while (it.hasNext()) {
        const QRegularExpressionMatch m = it.next();
        rebuilt += text.mid(lastPos, m.capturedStart() - lastPos);
        protectedSql.append(m.captured(0));
        rebuilt += QStringLiteral("\x01%1\x02").arg(protectedSql.size() - 1);
        lastPos = m.capturedEnd();
    }
    rebuilt += text.mid(lastPos);
    rebuilt.replace(QRegularExpression(QStringLiteral("(?=[A-H][、．])")), QStringLiteral("\n"));
    for (int i = 0; i < protectedSql.size(); ++i)
        rebuilt.replace(QStringLiteral("\x01%1\x02").arg(i), protectedSql.at(i));
    text = rebuilt;
    // 英文点/右括号选项标记：仅当前面是中文或右括号时断行，避免误伤 SQL 代码
    text.replace(QRegularExpression(QStringLiteral("(?<=[\\x{4e00}-\\x{9fff}）)])(?=[A-H][.)])")),
                 QStringLiteral("\n"));
    const QStringList lines = text.split(QLatin1Char('\n'), Qt::SkipEmptyParts);
    QStringList out;
    for (const QString &line : lines) {
        const QString trimmed = line.trimmed();
        // 选项行尾部粘连的下一题题号（如 "D、唯一索引4、下列..."）断行
        if (QRegularExpression(QStringLiteral("^[A-H][、．.)]")).match(trimmed).hasMatch()) {
            QString split = trimmed;
            split.replace(QRegularExpression(QStringLiteral("(?<=\\D)(?=\\d{1,3}[、])")),
                          QStringLiteral("\n"));
            for (const QString &piece : split.split(QLatin1Char('\n'), Qt::SkipEmptyParts))
                out.append(piece.trimmed());
        } else {
            out.append(trimmed);
        }
    }
    return out.join(QLatin1Char('\n'));
}

// ------------------------- HTML 答案表解析 -------------------------

struct HtmlTable {
    QList<QStringList> rows;
};

HtmlTable parseHtmlTable(const QString &tableInner)
{
    HtmlTable table;
    static const QRegularExpression rowRe(
        QStringLiteral("<tr\\b[^>]*>(.*?)</tr>"),
        QRegularExpression::CaseInsensitiveOption | QRegularExpression::DotMatchesEverythingOption);
    static const QRegularExpression cellRe(
        QStringLiteral("<t[dh]\\b[^>]*>(.*?)</t[dh]>"),
        QRegularExpression::CaseInsensitiveOption | QRegularExpression::DotMatchesEverythingOption);
    QRegularExpressionMatchIterator rows = rowRe.globalMatch(tableInner);
    while (rows.hasNext()) {
        const QString rowHtml = rows.next().captured(1);
        QStringList cells;
        QRegularExpressionMatchIterator cellsIt = cellRe.globalMatch(rowHtml);
        while (cellsIt.hasNext()) {
            const QString cellHtml = cellsIt.next().captured(1);
            QString text = stripHtmlToText(cellHtml);
            text = unescapeMarkdown(text);
            text.remove(QRegularExpression(QStringLiteral("\\*\\*(.+?)\\*\\*")));
            cells.append(text.trimmed());
        }
        if (!cells.isEmpty())
            table.rows.append(cells);
    }
    return table;
}

bool isNumberHeader(const QString &cell)
{
    const QString s = cell.simplified();
    return s.contains(QStringLiteral("题号")) || s.contains(QStringLiteral("序号"))
           || s == QStringLiteral("题");
}

bool isAnswerHeader(const QString &cell)
{
    const QString s = cell.simplified();
    return s.contains(QStringLiteral("答案"));
}

// 解析一张答案表。识别三种 MinerU 实际排版：
//  1) 横排多组「题号 / 答案」列（选择题 1–90）；
//  2) 「题号」行 + 「答案」行交替的转置表（判断题 1–38）；
//  3) 普通两列「题号 | 答案」表。
bool parseAnswerTableRows(const HtmlTable &table, const QString &section,
                          QList<AnswerEntry> *entries)
{
    if (!entries || table.rows.isEmpty())
        return false;

    auto addEntry = [&](int number, const QString &answer) {
        if (number <= 0)
            return;
        QString cleaned = answer.simplified();
        if (cleaned.isEmpty())
            return;
        AnswerEntry e;
        e.number = number;
        e.section = section.isEmpty() ? QStringLiteral("unknown") : section;
        e.answer = cleaned;
        entries->append(e);
    };

    // 情况 1 / 3：表头含「题号」且紧邻下一列为「答案」
    for (int r = 0; r < table.rows.size(); ++r) {
        const QStringList &row = table.rows.at(r);
        QList<QPair<int, int>> pairs;   // (题号列, 答案列)
        for (int c = 0; c + 1 < row.size(); ++c) {
            if (isNumberHeader(row.at(c)) && isAnswerHeader(row.at(c + 1)))
                pairs.append(qMakePair(c, c + 1));
        }
        if (pairs.isEmpty())
            continue;
        for (int rr = r + 1; rr < table.rows.size(); ++rr) {
            const QStringList &data = table.rows.at(rr);
            for (const auto &pair : pairs) {
                if (pair.first >= data.size() || pair.second >= data.size())
                    continue;
                const QString numText = data.at(pair.first).simplified();
                static const QRegularExpression leadingNumRe(QStringLiteral("^(\\d{1,3})\\s*$"));
                const QRegularExpressionMatch nm = leadingNumRe.match(numText);
                if (!nm.hasMatch())
                    continue;
                addEntry(nm.captured(1).toInt(), data.at(pair.second));
            }
        }
        return true;
    }

    // 情况 2：转置表（「题号」行后紧跟「答案」行）
    bool found = false;
    int i = 0;
    while (i < table.rows.size()) {
        const QStringList &row = table.rows.at(i);
        if (row.isEmpty() || !isNumberHeader(row.at(0)) || row.size() < 2) {
            ++i;
            continue;
        }
        QList<int> numbers;
        bool numeric = true;
        for (int c = 1; c < row.size(); ++c) {
            const QString t = row.at(c).simplified();
            if (t.isEmpty()) {
                numbers.append(0);
                continue;
            }
            bool ok = false;
            const int v = t.toInt(&ok);
            if (!ok) {
                numeric = false;
                break;
            }
            numbers.append(v);
        }
        if (!numeric) {
            ++i;
            continue;
        }
        if (i + 1 < table.rows.size() && !table.rows.at(i + 1).isEmpty()
            && isAnswerHeader(table.rows.at(i + 1).at(0))) {
            const QStringList &ansRow = table.rows.at(i + 1);
            for (int c = 0; c < numbers.size() && c + 1 < ansRow.size(); ++c) {
                if (numbers.at(c) > 0)
                    addEntry(numbers.at(c), ansRow.at(c + 1));
            }
            found = true;
            i += 2;
            continue;
        }
        ++i;
    }
    return found;
}

} // namespace

QList<QuestionCandidate> QuestionExtractorPlugin::extract(const QString &markdown,
                                                           QStringList *warnings) const
{
    QList<QuestionCandidate> result;
    const QStringList lines = normalizeLayout(markdown).split(QLatin1Char('\n'), Qt::SkipEmptyParts);

    // 按题号行切块，并跟踪当前分节（一、选择题 / 二、判断题 / 三、综合查询题 ...）
    struct Block { int number = 0; QString section; QStringList lines; };
    QList<Block> blocks;
    Block current;
    QString currentSection;

    // 处理 OCR 把下一题题号粘在当前行末尾的情况（如 "...结果的全部值64、在SQL语言中..."）；
    // 仅当粘连数字恰为 current.number + 1 时拆题，避免误伤正文中的普通数字（如 "5、25号"）。
    auto appendContent = [&](QString content) {
        static const QRegularExpression gluedSepRe(
            QStringLiteral("(?<!\\d)([1-9]\\d{0,2})\\s*[、.．)）]\\s*"));
        while (!content.isEmpty() && current.number > 0) {
            int splitPos = -1;
            int nextNumber = 0;
            QRegularExpressionMatchIterator it = gluedSepRe.globalMatch(content);
            while (it.hasNext()) {
                const QRegularExpressionMatch gm = it.next();
                const int n = gm.captured(1).toInt();
                if (n == current.number + 1 && gm.capturedStart() > 0) {
                    splitPos = gm.capturedStart();
                    nextNumber = n;
                    break;
                }
            }
            if (splitPos <= 0)
                break;
            const QString head = content.left(splitPos).trimmed();
            const QString tail = content.mid(splitPos).trimmed();
            if (!head.isEmpty())
                current.lines.append(head);
            blocks.append(current);
            current = Block();
            current.number = nextNumber;
            current.section = currentSection.isEmpty() ? QStringLiteral("unknown") : currentSection;
            const QRegularExpressionMatch tm = numberLineRe().match(tail);
            content = tm.hasMatch() ? tm.captured(1) : QString();
        }
        if (!content.isEmpty() && current.number > 0)
            current.lines.append(content);
    };

    for (const QString &raw : lines) {
        const QString trimmed = raw.trimmed();
        if (trimmed.isEmpty())
            continue;

        const QString section = detectSectionLine(trimmed);
        if (!section.isEmpty()) {
            // 分节结束上一分节的最后一题，避免分节标题后的说明文字污染上一题题干
            if (current.number > 0) {
                blocks.append(current);
                current = Block();
            }
            currentSection = section;
            continue;   // 分节标题不是题目内容，避免并入上一题题干
        }
        // 试卷中的得分表/数据表等纯 HTML 表格行不是题目正文，跳过以免污染题干
        if (trimmed.startsWith(QLatin1String("<table"), Qt::CaseInsensitive))
            continue;

        QRegularExpressionMatch m = numberLineRe().match(trimmed);
        if (m.hasMatch()) {
            if (current.number > 0)
                blocks.append(current);
            current = Block();
            QString numPart = trimmed;
            numPart.remove(QRegularExpression(QStringLiteral("^\\s*第")));
            current.number = numPart.section(QRegularExpression(QStringLiteral("[.、．)）题\\s]")), 0, 0)
                                    .toInt();
            current.section = currentSection.isEmpty() ? QStringLiteral("unknown") : currentSection;
            appendContent(m.captured(1));   // 题号后的题干首行（含可能的粘连下一题）
        } else if (current.number > 0) {
            appendContent(trimmed);
        }
    }
    if (current.number > 0)
        blocks.append(current);

    for (const Block &block : blocks) {
        QuestionCandidate candidate;
        candidate.number = block.number;
        candidate.section = block.section;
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
            // 选项在 OCR 中被折成多行时，未带标记的续行应并回上一个选项而非题干
            if (!optionLines.isEmpty()) {
                optionLines.last() += QStringLiteral(" ") + cleanLine(line);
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
        const bool hasBlank = stem.contains(QRegularExpression(
                                  QStringLiteral("_{2,}|（[\\s　]*）|\\([\\s　]{2,}\\)")));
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
        } else if (block.section == QLatin1String("judged")) {
            // 判断题分节的题目在试卷中通常无选项、无答案；先按判断题型占位，
            // 待答案文档合并时按 T/F 填入正确选项。
            candidate.type = QuestionType::Judge;
            candidate.options = QStringList{ QStringLiteral("正确"), QStringLiteral("错误") };
            const int j = judgeIndex(answerText);
            if (j >= 0)
                candidate.correctOptions = { j };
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

QList<AnswerEntry> QuestionExtractorPlugin::extractAnswers(const QString &markdown,
                                                            QStringList *warnings) const
{
    QList<AnswerEntry> entries;
    QHash<QString, int> indexByKey;
    auto upsert = [&](const AnswerEntry &e) {
        if (!e.isValid())
            return;
        const QString key = e.section + QLatin1Char('#') + QString::number(e.number);
        const auto it = indexByKey.constFind(key);
        if (it != indexByKey.constEnd()) {
            entries[it.value()] = e;
        } else {
            indexByKey.insert(key, entries.size());
            entries.append(e);
        }
    };

    // 第一遍：按文档顺序处理 HTML 表格，识别答案表；非答案表（如综合题单格表）
    // 还原为纯文本留给第二遍编号段落解析。
    QString bodyText;
    QString currentSection;
    int lastPos = 0;
    static const QRegularExpression tableRe(
        QStringLiteral("<table\\b[^>]*>(.*?)</table>"),
        QRegularExpression::CaseInsensitiveOption | QRegularExpression::DotMatchesEverythingOption);
    QRegularExpressionMatchIterator tables = tableRe.globalMatch(markdown);
    while (tables.hasNext()) {
        const QRegularExpressionMatch m = tables.next();
        const QString segment = markdown.mid(lastPos, m.capturedStart() - lastPos);
        const QStringList segLines = segment.split(QLatin1Char('\n'));
        for (const QString &line : segLines) {
            const QString sec = detectSectionLine(line);
            if (!sec.isEmpty())
                currentSection = sec;
        }
        bodyText += segment;

        const HtmlTable table = parseHtmlTable(m.captured(1));
        QList<AnswerEntry> tableEntries;
        const bool isAnswerTable = parseAnswerTableRows(table, currentSection, &tableEntries);
        if (isAnswerTable) {
            for (const AnswerEntry &e : tableEntries)
                upsert(e);
            bodyText += QStringLiteral("\n");
        } else {
            for (const QStringList &row : table.rows) {
                for (const QString &cell : row) {
                    if (!cell.trimmed().isEmpty())
                        bodyText += cell.trimmed() + QLatin1Char('\n');
                }
            }
            bodyText += QLatin1Char('\n');
        }
        lastPos = m.capturedEnd();
    }
    bodyText += markdown.mid(lastPos);

    // 第二遍：解析编号段落（综合查询题参考答案 / 简答题参考答案）
    struct Pending {
        int number = 0;
        QString section;
        QStringList parts;
    };
    Pending pending;
    currentSection.clear();
    auto finalizePending = [&]() {
        if (pending.number > 0 && !pending.parts.isEmpty()) {
            AnswerEntry e;
            e.number = pending.number;
            e.section = pending.section.isEmpty() ? QStringLiteral("unknown") : pending.section;
            e.answer = pending.parts.join(QLatin1Char(' ')).simplified();
            upsert(e);
        }
        pending = Pending();
    };

    static const QRegularExpression bodyNumberRe(
        QStringLiteral("^\\s*(\\d{1,3})\\s*[、.．)）]\\s*(\\S.*)$"));
    const QStringList bodyLines = bodyText.split(QLatin1Char('\n'));
    for (const QString &raw : bodyLines) {
        const QString line = raw.trimmed();
        if (line.isEmpty())
            continue;
        const QString sec = detectSectionLine(line);
        if (!sec.isEmpty()) {
            finalizePending();
            currentSection = sec;
            continue;
        }
        QString metaLine = line;
        metaLine.remove(QRegularExpression(QStringLiteral("^#{1,6}\\s*")));
        if (metaLine.startsWith(QStringLiteral("答题卡答案")) || metaLine.startsWith(QStringLiteral("注："))
            || metaLine.startsWith(QStringLiteral("注:")) || metaLine.startsWith(QStringLiteral("参考答案"))) {
            finalizePending();
            continue;
        }
        const QString cleaned = cleanLine(line);
        if (cleaned.isEmpty())
            continue;
        QRegularExpressionMatch nm = bodyNumberRe.match(cleaned);
        if (nm.hasMatch()) {
            finalizePending();
            pending.number = nm.captured(1).toInt();
            pending.section = currentSection;
            pending.parts.append(nm.captured(2).trimmed());
        } else if (pending.number > 0) {
            pending.parts.append(cleaned);
        }
    }
    finalizePending();

    if (entries.isEmpty() && warnings)
        warnings->append(QStringLiteral("未从答案文档中识别出答案表或编号参考答案，请人工校对。"));
    return entries;
}

QList<QuestionCandidate> QuestionExtractorPlugin::mergeAnswers(
    const QList<QuestionCandidate> &candidates, const QList<AnswerEntry> &answers,
    QStringList *warnings) const
{
    auto inferEntrySection = [](const AnswerEntry &e) {
        if (!e.section.isEmpty() && e.section != QLatin1String("unknown"))
            return e.section;
        const QString a = e.answer.trimmed();
        if (a.compare(QLatin1String("t"), Qt::CaseInsensitive) == 0
            || a.compare(QLatin1String("f"), Qt::CaseInsensitive) == 0
            || judgeIndex(a) >= 0) {
            return QStringLiteral("judged");
        }
        if (QRegularExpression(QStringLiteral("^[A-Ha-h][A-Ha-h,，、\\s]*$")).match(a).hasMatch())
            return QStringLiteral("choice");
        return QStringLiteral("subjective");
    };
    auto inferCandidateSection = [](const QuestionCandidate &c) {
        if (!c.section.isEmpty() && c.section != QLatin1String("unknown"))
            return c.section;
        if (c.type == QuestionType::Judge)
            return QStringLiteral("judged");
        if (c.type == QuestionType::Single || c.type == QuestionType::Multiple)
            return QStringLiteral("choice");
        return QStringLiteral("subjective");
    };

    QHash<QString, AnswerEntry> answerByKey;
    for (const AnswerEntry &e : answers) {
        if (!e.isValid())
            continue;
        answerByKey.insert(inferEntrySection(e) + QLatin1Char('#') + QString::number(e.number), e);
    }

    QList<QuestionCandidate> out = candidates;
    int mergedCount = 0;
    int invalidCount = 0;
    for (QuestionCandidate &c : out) {
        const QString candSection = inferCandidateSection(c);
        const QString key = candSection + QLatin1Char('#') + QString::number(c.number);
        const auto it = answerByKey.constFind(key);
        if (it == answerByKey.constEnd())
            continue;
        const AnswerEntry &entry = it.value();

        if (candSection == QLatin1String("judged")) {
            const int j = judgeIndex(entry.answer);
            if (j < 0) {
                if (warnings)
                    warnings->append(QStringLiteral("第 %1 题（判断题）答案无法识别：%2")
                                         .arg(c.number).arg(entry.answer.left(20)));
                ++invalidCount;
                continue;
            }
            c.type = QuestionType::Judge;
            if (c.options.size() < 2)
                c.options = QStringList{ QStringLiteral("正确"), QStringLiteral("错误") };
            c.correctOptions = { j };
            if (c.score <= 0.0)
                c.score = 1.0;
            ++mergedCount;
            continue;
        }
        if (candSection == QLatin1String("choice")) {
            if (c.options.size() < 2) {
                if (warnings)
                    warnings->append(QStringLiteral("第 %1 题选项不足，无法合并选择题答案").arg(c.number));
                ++invalidCount;
                continue;
            }
            const QList<int> idx = parseOptionIndices(entry.answer);
            QList<int> valid;
            for (int i : idx) {
                if (i >= 0 && i < c.options.size())
                    valid.append(i);
            }
            if (valid.isEmpty()) {
                if (warnings) {
                    if (!idx.isEmpty())
                        warnings->append(QStringLiteral("第 %1 题（选择题）答案 %2 超出选项范围，请人工校对")
                                             .arg(c.number).arg(entry.answer.left(20)));
                    else
                        warnings->append(QStringLiteral("第 %1 题（选择题）答案无法识别：%2")
                                             .arg(c.number).arg(entry.answer.left(20)));
                }
                ++invalidCount;
                continue;
            }
            c.type = valid.size() > 1 ? QuestionType::Multiple : QuestionType::Single;
            c.correctOptions = valid;
            if (c.score <= 0.0)
                c.score = 1.0;
            ++mergedCount;
            continue;
        }
        if (candSection == QLatin1String("fillblank")) {
            const QStringList parts = entry.answer.split(
                QRegularExpression(QStringLiteral("[;；\\n]")), Qt::SkipEmptyParts);
            c.blankAnswers.clear();
            for (const QString &p : parts)
                c.blankAnswers.append(p.trimmed());
            if (c.blankAnswers.isEmpty())
                c.blankAnswers.append(entry.answer.trimmed());
            ++mergedCount;
            continue;
        }
        // 主观题：填入参考答案（保留原题型，不评分）
        if (c.referenceAnswer.trimmed().isEmpty())
            c.referenceAnswer = entry.answer;
        c.score = 0.0;
        ++mergedCount;
    }

    QSet<QString> candidateKeys;
    for (const QuestionCandidate &c : out)
        candidateKeys.insert(inferCandidateSection(c) + QLatin1Char('#') + QString::number(c.number));
    int unmatched = 0;
    for (auto it = answerByKey.constBegin(); it != answerByKey.constEnd(); ++it) {
        if (!candidateKeys.contains(it.key()))
            ++unmatched;
    }
    if (warnings) {
        warnings->append(QStringLiteral("答案合并完成：%1 道题已填充答案，%2 条答案未匹配到题目%3")
                             .arg(mergedCount).arg(unmatched)
                             .arg(invalidCount > 0 ? QStringLiteral("，%1 道题答案无效").arg(invalidCount)
                                                   : QString()));
    }
    return out;
}

} // namespace qe
