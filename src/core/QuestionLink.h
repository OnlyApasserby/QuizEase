#pragma once
// ============================================================================
//  QuestionLink —— 网页端提问链接构造（EX2，借鉴 LPP DeepSeekLink 纯函数做法）
//  目标地址：https://chat.deepseek.com/?q=<提问文本>&autosend=1&search=1
//  仅做字符串处理与 URL 编码，不访问网络/磁盘/UI，便于单元测试。
// ============================================================================
#include "api/qe_types.h"

#include <QString>
#include <QUrl>

namespace qe {

struct QuestionLink {
    QUrl url;
    QString question;   // 实际写入 q 参数的提问原文（未编码）
    QString reason;     // 失败原因，成功时为空

    bool isValid() const { return url.isValid() && !question.isEmpty(); }
};

class QuestionLinkBuilder
{
public:
    // q 文本上限，避免超长题干/选项拼出的 URL 在浏览器或网页端被截断
    static constexpr int kMaxQuestionLength = 1000;

    static QString host() { return QStringLiteral("chat.deepseek.com"); }
    static QString baseUrl() { return QStringLiteral("https://chat.deepseek.com/"); }

    // 从当前题目 + 可选作答内容提取提问文本（折叠空白、去首尾引号、截断）
    static QString extractQuestion(const Question &question, const AnswerValue *answer = nullptr);

    // 由提问文本生成完整链接（q + autosend=1 + search=1，UTF-8 百分号编码）
    static QuestionLink build(const QString &question);

    // 题目 -> 提问文本 -> 链接
    static QuestionLink buildForQuestion(const Question &question,
                                         const AnswerValue *answer = nullptr);
};

} // namespace qe
