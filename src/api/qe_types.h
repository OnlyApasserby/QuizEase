#pragma once
// ============================================================================
//  qe_types.h —— 跨插件与宿主共享的纯数据结构（POCO）
//  约束：不含任何 Qt UI 头文件与数据库操作。
// ============================================================================
#include <QList>
#include <QMetaType>
#include <QString>
#include <QStringList>

namespace qe {

// 六种题型：前四种客观题（自动判分计入总成绩），后两种主观题（只标记是否做过）
enum class QuestionType {
    Single,        // 单选   QRadioButton
    Multiple,      // 多选   QCheckBox
    Judge,         // 判断   QRadioButton（正确/错误）
    FillBlank,     // 填空   QLineEdit
    ShortAnswer,   // 简答   QTextEdit
    Proof          // 证明   QTextEdit
};

QString questionTypeToString(QuestionType type);
QuestionType questionTypeFromString(const QString &text);
QString questionTypeDisplayName(QuestionType type);
bool isObjective(QuestionType type);

// 一次作答：按题型使用不同字段
struct AnswerValue {
    QList<int> selected;      // 单选/多选/判断：选项下标
    QStringList blanks;       // 填空：逐空文本
    QString text;             // 简答/证明：作答文本（纯文本 LaTeX）

    bool isEmpty() const;
};

// 题目
struct Question {
    int id = 0;
    int bankId = 0;
    QuestionType type = QuestionType::Single;
    QString stem;                      // 题干（纯文本 LaTeX）
    QStringList options;               // 选项；判断题固定为 正确 / 错误
    QList<int> correctOptions;         // 客观题：正确选项下标（升序）
    QStringList blankAnswers;          // 填空：每个空可接受答案（"|" 分隔多个可接受写法）
    QString referenceAnswer;           // 简答/证明：参考答案或评分要点（纯文本 LaTeX）
    QString analysis;                  // 解析
    double score = 1.0;                // 分值（仅客观题计入总成绩）
    int difficulty = 0;                // 难度
    QStringList tags;
    QString sourceRef;                 // 来源文件与页码

    bool isValid() const { return id > 0 && !stem.trimmed().isEmpty(); }
};

// 一次作答是否已完成（EX2：选择/判断需有选项，填空各空非空，主观题文本非空）
bool hasProvidedAnswer(const Question &question, const AnswerValue &answer);

// 判分结果
struct GradeResult {
    bool isObjective = true;           // 是否客观题
    bool attempted = false;            // 是否已作答（主观题用此标记）
    bool correct = false;              // 仅客观题有意义
    double score = 0.0;                // 仅客观题得分
    double maxScore = 0.0;             // 仅客观题满分
    QString feedback;                  // 展示给用户的反馈

    static GradeResult subjective(bool attempted);
};

// 文档解析结果（统一中间表示）
struct ParseResult {
    QString markdown;
    int pageCount = 0;
    QString format;
    QStringList warnings;
};

// 答案文档中抽取的一条答案（按「分节分类 + 题号」定位）
struct AnswerEntry {
    int number = 0;                    // 题号（分节内从 1 开始）
    QString section;                   // 分节分类：choice / judged / fillblank / subjective / unknown
    QString answer;                    // 原始答案文本（选择题如 C/AB，判断题 T/F，主观题为参考答案）

    bool isValid() const { return number > 0 && !answer.trimmed().isEmpty(); }
};

// 题目抽取候选项
struct QuestionCandidate {
    int number = 0;                    // 文档内题号（分节内编号）
    QString section;                   // 所在分节分类：choice / judged / fillblank / subjective / unknown
    QuestionType type = QuestionType::Single;
    QString stem;
    QStringList options;
    QList<int> correctOptions;
    QStringList blankAnswers;
    QString referenceAnswer;
    QString analysis;
    double score = 1.0;
    int difficulty = 0;

    bool isValid() const { return !stem.trimmed().isEmpty(); }
};

// 一次练习会话的汇总
struct PracticeSummary {
    int total = 0;
    int objectiveTotal = 0;
    int objectiveCorrect = 0;
    int subjectiveAttempted = 0;
    int subjectiveTotal = 0;
    double score = 0.0;                // 百分制，仅基于客观题
    double earnedScore = 0.0;
    double maxScore = 0.0;
};

} // namespace qe

Q_DECLARE_METATYPE(qe::QuestionType)
Q_DECLARE_METATYPE(qe::AnswerValue)
Q_DECLARE_METATYPE(qe::Question)
Q_DECLARE_METATYPE(qe::GradeResult)
