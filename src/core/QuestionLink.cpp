#include "core/QuestionLink.h"

#include <QStringList>
#include <QUrlQuery>

namespace qe {

namespace {

QString normalizeText(const QString &text)
{
    QString cleaned = text.simplified();
    while (cleaned.size() >= 2) {
        const QChar first = cleaned.at(0);
        const QChar last = cleaned.at(cleaned.size() - 1);
        const bool firstQuoted = first == QLatin1Char('"') || first == QLatin1Char('\'')
                                 || first == QChar(0x201C) || first == QChar(0x2018);
        const bool lastQuoted = last == QLatin1Char('"') || last == QLatin1Char('\'')
                                || last == QChar(0x201D) || last == QChar(0x2019);
        if (firstQuoted && lastQuoted)
            cleaned = cleaned.mid(1, cleaned.size() - 2).trimmed();
        else
            break;
    }
    return cleaned;
}

QString formatUserAnswer(const Question &q, const AnswerValue &answer)
{
    if (answer.isEmpty())
        return QString();
    if (q.type == QuestionType::Judge && !answer.selected.isEmpty()) {
        return answer.selected.first() == 0 ? QStringLiteral("正确") : QStringLiteral("错误");
    }
    if (q.type == QuestionType::Single || q.type == QuestionType::Multiple) {
        QStringList letters;
        for (int idx : answer.selected)
            letters.append(QChar(QLatin1Char('A').unicode() + idx));
        return letters.join(QLatin1Char(','));
    }
    if (q.type == QuestionType::FillBlank) {
        QStringList blanks;
        for (const QString &b : answer.blanks)
            if (!b.trimmed().isEmpty())
                blanks.append(b.trimmed());
        return blanks.join(QStringLiteral("；"));
    }
    return answer.text.trimmed();
}

} // namespace

QString QuestionLinkBuilder::extractQuestion(const Question &question, const AnswerValue *answer)
{
    QString content = normalizeText(question.stem);
    if (content.isEmpty())
        return QString();

    if (!question.options.isEmpty()) {
        QStringList optionParts;
        for (int i = 0; i < question.options.size(); ++i) {
            const QString letter = QString(QChar(QLatin1Char('A').unicode() + i));
            optionParts.append(QStringLiteral("%1、%2").arg(letter, normalizeText(question.options.at(i))));
        }
        content += QStringLiteral(" 选项：") + optionParts.join(QStringLiteral("；"));
    }
    if (answer) {
        const QString userAnswer = normalizeText(formatUserAnswer(question, *answer));
        if (!userAnswer.isEmpty())
            content += QStringLiteral(" 我的作答：") + userAnswer;
    }

    QString prompt = QStringLiteral("请解答并解析：") + content;
    if (prompt.size() > kMaxQuestionLength)
        prompt = prompt.left(kMaxQuestionLength);
    return prompt;
}

QuestionLink QuestionLinkBuilder::build(const QString &question)
{
    QuestionLink link;
    const QString cleaned = normalizeText(question);
    if (cleaned.isEmpty()) {
        link.reason = QStringLiteral("提问文本为空，无法生成网页提问链接。");
        return link;
    }
    link.question = cleaned;

    QUrlQuery query;
    query.addQueryItem(QStringLiteral("q"), cleaned);
    query.addQueryItem(QStringLiteral("autosend"), QStringLiteral("1"));
    query.addQueryItem(QStringLiteral("search"), QStringLiteral("1"));

    QUrl url;
    url.setScheme(QStringLiteral("https"));
    url.setHost(host());
    url.setPath(QStringLiteral("/"));
    url.setQuery(query.toString(QUrl::FullyEncoded), QUrl::StrictMode);

    if (!url.isValid() || url.host() != host()) {
        link.reason = QStringLiteral("生成的链接无效：%1").arg(url.errorString());
        return link;
    }
    link.url = url;
    return link;
}

QuestionLink QuestionLinkBuilder::buildForQuestion(const Question &question, const AnswerValue *answer)
{
    const QString text = extractQuestion(question, answer);
    if (text.isEmpty()) {
        QuestionLink invalid;
        invalid.reason = QStringLiteral("当前题目题干为空，无法生成网页提问链接。");
        return invalid;
    }
    return build(text);
}

} // namespace qe
