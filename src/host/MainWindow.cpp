#include "host/MainWindow.h"

#include "core/AppConfig.h"
#include "host/ImportDialog.h"

#include <QApplication>
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFileDialog>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMenuBar>
#include <QMessageBox>
#include <QPushButton>
#include <QScrollArea>
#include <QSplitter>
#include <QStatusBar>
#include <QTextEdit>
#include <QVBoxLayout>

#include <algorithm>

namespace qe {

namespace {
const QStringList kTypeFilterNames = {
    QStringLiteral("全部题型"),
    QStringLiteral("单选题"), QStringLiteral("多选题"), QStringLiteral("判断题"),
    QStringLiteral("填空题"), QStringLiteral("简答题"), QStringLiteral("证明题")
};
const QList<QuestionType> kTypeFilterValues = {
    QuestionType::Single, QuestionType::Multiple, QuestionType::Judge,
    QuestionType::FillBlank, QuestionType::ShortAnswer, QuestionType::Proof
};
} // namespace

MainWindow::MainWindow(PluginManager &plugins, QuestionDao &dao, QWidget *parent)
    : QMainWindow(parent), m_plugins(plugins), m_dao(dao)
{
    setWindowTitle(QStringLiteral("QuizEase —— 练习平台"));
    resize(1100, 720);

    // 左侧：题库 / 题型筛选 / 题目列表
    auto *bankLabel = new QLabel(QStringLiteral("题库"), this);
    m_bankCombo = new QComboBox(this);
    m_typeCombo = new QComboBox(this);
    m_typeCombo->addItems(kTypeFilterNames);
    m_questionList = new QListWidget(this);

    auto *leftLayout = new QVBoxLayout;
    leftLayout->addWidget(bankLabel);
    leftLayout->addWidget(m_bankCombo);
    leftLayout->addWidget(new QLabel(QStringLiteral("题型筛选"), this));
    leftLayout->addWidget(m_typeCombo);
    leftLayout->addWidget(m_questionList, 1);
    auto *leftWidget = new QWidget(this);
    leftWidget->setLayout(leftLayout);
    leftWidget->setMinimumWidth(260);

    // 右侧：题干 + 作答区 + 反馈 + 参考答案
    m_typeBadge = new QLabel(this);
    m_stemLabel = new QLabel(this);
    m_stemLabel->setWordWrap(true);
    m_stemLabel->setTextFormat(Qt::PlainText);   // 纯文本 LaTeX

    auto *stemBox = new QGroupBox(QStringLiteral("题目"), this);
    auto *stemLayout = new QVBoxLayout(stemBox);
    stemLayout->addWidget(m_typeBadge);
    stemLayout->addWidget(m_stemLabel);

    m_answerContainer = new QWidget(this);
    m_answerLayout = new QVBoxLayout(m_answerContainer);
    m_answerLayout->setContentsMargins(0, 0, 0, 0);
    auto *answerScroll = new QScrollArea(this);
    answerScroll->setWidgetResizable(true);
    answerScroll->setWidget(m_answerContainer);
    answerScroll->setMinimumHeight(200);

    m_feedbackLabel = new QLabel(this);
    m_feedbackLabel->setWordWrap(true);
    m_referenceEdit = new QTextEdit(this);
    m_referenceEdit->setReadOnly(true);
    m_referenceEdit->setAcceptRichText(false);
    m_referenceEdit->setPlaceholderText(QStringLiteral("提交后可查看参考答案与解析"));
    m_referenceEdit->setMaximumHeight(160);

    auto *prevNext = new QHBoxLayout;
    m_prevButton = new QPushButton(QStringLiteral("上一题"), this);
    m_nextButton = new QPushButton(QStringLiteral("下一题"), this);
    m_submitButton = new QPushButton(QStringLiteral("提交本题"), this);
    auto *finishButton = new QPushButton(QStringLiteral("结束练习并查看成绩"), this);
    prevNext->addWidget(m_prevButton);
    prevNext->addWidget(m_nextButton);
    prevNext->addStretch(1);
    prevNext->addWidget(m_submitButton);
    prevNext->addWidget(finishButton);

    auto *rightLayout = new QVBoxLayout;
    rightLayout->addWidget(stemBox);
    rightLayout->addWidget(new QLabel(QStringLiteral("作答区"), this));
    rightLayout->addWidget(answerScroll, 1);
    rightLayout->addWidget(m_feedbackLabel);
    rightLayout->addWidget(new QLabel(QStringLiteral("参考答案 / 解析"), this));
    rightLayout->addWidget(m_referenceEdit);
    rightLayout->addLayout(prevNext);
    auto *rightWidget = new QWidget(this);
    rightWidget->setLayout(rightLayout);

    auto *splitter = new QSplitter(Qt::Horizontal, this);
    splitter->addWidget(leftWidget);
    splitter->addWidget(rightWidget);
    splitter->setStretchFactor(0, 0);
    splitter->setStretchFactor(1, 1);
    setCentralWidget(splitter);

    // 菜单栏
    auto *bankMenu = menuBar()->addMenu(QStringLiteral("题库"));
    bankMenu->addAction(QStringLiteral("手动添加题目"), this, &MainWindow::onAddQuestion);
    bankMenu->addAction(QStringLiteral("导入文档（MinerU）"), this, &MainWindow::onImportDocument);
    bankMenu->addSeparator();
    bankMenu->addAction(QStringLiteral("结束练习并查看成绩"), this, &MainWindow::onFinishSession);

    auto *settingsMenu = menuBar()->addMenu(QStringLiteral("设置"));
    settingsMenu->addAction(QStringLiteral("MinerU Token"), this, &MainWindow::onConfigureToken);
    settingsMenu->addAction(QStringLiteral("插件信息"), this, &MainWindow::onAboutPlugins);

    connect(m_bankCombo, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, &MainWindow::onBankChanged);
    connect(m_typeCombo, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, &MainWindow::onTypeFilterChanged);
    connect(m_questionList, &QListWidget::currentRowChanged, this, &MainWindow::onQuestionSelected);
    connect(m_prevButton, &QPushButton::clicked, this, &MainWindow::onPrev);
    connect(m_nextButton, &QPushButton::clicked, this, &MainWindow::onNext);
    connect(m_submitButton, &QPushButton::clicked, this, &MainWindow::onSubmit);
    connect(finishButton, &QPushButton::clicked, this, &MainWindow::onFinishSession);

    reloadBankList();
    if (m_bankCombo->count() > 0)
        m_sessionId = m_dao.startSession(m_dao.defaultBankId());
    statusBar()->showMessage(QStringLiteral("就绪"));
}

void MainWindow::reloadBankList()
{
    m_bankCombo->blockSignals(true);
    m_bankCombo->clear();
    const QList<BankInfo> banks = m_dao.banks();
    for (const BankInfo &b : banks)
        m_bankCombo->addItem(b.name, b.id);
    m_bankCombo->blockSignals(false);
    reloadQuestionList();
}

void MainWindow::onBankChanged(int)
{
    m_sessionId = m_dao.startSession(m_bankCombo->currentData().toInt());
    m_savedAnswers.clear();
    m_savedGrades.clear();
    m_sessionFinished = false;
    reloadQuestionList();
}

void MainWindow::onTypeFilterChanged(int)
{
    reloadQuestionList();
}

void MainWindow::reloadQuestionList()
{
    m_questionList->clear();
    m_questions.clear();
    const int bankId = m_bankCombo->currentData().toInt();
    const bool filter = m_typeCombo->currentIndex() > 0;
    const QuestionType type = filter ? kTypeFilterValues.at(m_typeCombo->currentIndex() - 1)
                                     : QuestionType::Single;
    m_questions = m_dao.questions(bankId, type, filter);

    for (int i = 0; i < m_questions.size(); ++i) {
        const Question &q = m_questions.at(i);
        const QString mark = m_savedGrades.contains(q.id)
                                 ? (m_savedGrades.value(q.id).correct ? QStringLiteral("✓ ")
                                                                      : QStringLiteral("✗ "))
                                 : QString();
        m_questionList->addItem(QStringLiteral("%1%2. [%3] %4")
                                    .arg(mark).arg(i + 1)
                                    .arg(questionTypeDisplayName(q.type))
                                    .arg(q.stem.left(40)));
    }
    if (!m_questions.isEmpty())
        m_questionList->setCurrentRow(0);
    else
        showQuestionAt(-1);
    updateStatusBar();
}

void MainWindow::clearAnswerArea()
{
    if (m_editor) {
        m_answerLayout->removeWidget(m_editor);
        delete m_editor;
        m_editor = nullptr;
    }
}

void MainWindow::showQuestionAt(int index)
{
    clearAnswerArea();
    m_currentIndex = index;
    m_feedbackLabel->clear();
    m_referenceEdit->clear();
    if (index < 0 || index >= m_questions.size()) {
        m_stemLabel->clear();
        m_typeBadge->clear();
        m_submitButton->setEnabled(false);
        return;
    }

    const Question &q = m_questions.at(index);
    m_typeBadge->setText(QStringLiteral("%1  ·  分值 %2  ·  难度 %3")
                             .arg(questionTypeDisplayName(q.type))
                             .arg(isObjective(q.type) ? QString::number(q.score, 'g', 2)
                                                      : QStringLiteral("不计分"))
                             .arg(q.difficulty));
    m_stemLabel->setText(q.stem);
    m_submitButton->setEnabled(true);

    IQuestionTypePlugin *plugin = m_plugins.questionTypePlugin(q.type);
    if (!plugin) {
        m_feedbackLabel->setText(QStringLiteral("未找到题型插件：%1").arg(questionTypeDisplayName(q.type)));
        return;
    }
    m_editor = plugin->createEditor(m_answerContainer);
    m_editor->configure(q);
    m_answerLayout->addWidget(m_editor);

    if (m_savedAnswers.contains(q.id)) {
        m_editor->restoreAnswer(m_savedAnswers.value(q.id));
        const GradeResult g = m_savedGrades.value(q.id);
        m_feedbackLabel->setText(gradeFeedbackText(q, g));
        m_referenceEdit->setPlainText(
            QStringLiteral("参考答案：%1\n\n解析：%2")
                .arg(q.referenceAnswer.isEmpty() ? QStringLiteral("（无）") : q.referenceAnswer,
                     q.analysis.isEmpty() ? QStringLiteral("（无）") : q.analysis));
    }
    updateStatusBar();
}

void MainWindow::onQuestionSelected(int row)
{
    showQuestionAt(row);
}

void MainWindow::onSubmit()
{
    if (m_currentIndex < 0 || m_currentIndex >= m_questions.size() || !m_editor)
        return;
    const Question &q = m_questions.at(m_currentIndex);
    IQuestionTypePlugin *plugin = m_plugins.questionTypePlugin(q.type);
    if (!plugin)
        return;

    const AnswerValue answer = m_editor->collectAnswer();
    const GradeResult grade = plugin->grade(q, answer);
    m_savedAnswers.insert(q.id, answer);
    m_savedGrades.insert(q.id, grade);
    if (m_sessionId > 0)
        m_dao.saveAnswer(m_sessionId, q, answer, grade);

    m_feedbackLabel->setText(gradeFeedbackText(q, grade));
    m_referenceEdit->setPlainText(
        QStringLiteral("参考答案：%1\n\n解析：%2")
            .arg(q.referenceAnswer.isEmpty() ? QStringLiteral("（无）") : q.referenceAnswer,
                 q.analysis.isEmpty() ? QStringLiteral("（无）") : q.analysis));
    m_editor->setReadOnly(true);
    reloadQuestionList();
    m_questionList->setCurrentRow(m_currentIndex);
    updateStatusBar();
}

QString MainWindow::gradeFeedbackText(const Question &q, const GradeResult &g) const
{
    if (!g.isObjective) {
        return QStringLiteral("【主观题】%1（不计入总成绩）")
            .arg(g.attempted ? QStringLiteral("已做过") : QStringLiteral("未作答"));
    }
    return QStringLiteral("【客观题】%1  得分 %2 / %3")
        .arg(g.feedback).arg(g.score, 0, 'g', 2).arg(g.maxScore, 0, 'g', 2);
}

void MainWindow::onShowAnswer()
{
    if (m_currentIndex >= 0 && m_currentIndex < m_questions.size()) {
        const Question &q = m_questions.at(m_currentIndex);
        m_referenceEdit->setPlainText(
            QStringLiteral("参考答案：%1\n\n解析：%2")
                .arg(q.referenceAnswer.isEmpty() ? QStringLiteral("（无）") : q.referenceAnswer,
                     q.analysis.isEmpty() ? QStringLiteral("（无）") : q.analysis));
    }
}

void MainWindow::onPrev()
{
    if (m_currentIndex > 0)
        m_questionList->setCurrentRow(m_currentIndex - 1);
}

void MainWindow::onNext()
{
    if (m_currentIndex >= 0 && m_currentIndex + 1 < m_questions.size())
        m_questionList->setCurrentRow(m_currentIndex + 1);
}

void MainWindow::updateStatusBar()
{
    int objectiveDone = 0, objectiveTotal = 0, subjectiveDone = 0, subjectiveTotal = 0;
    double earned = 0.0, max = 0.0;
    for (const Question &q : m_questions) {
        if (isObjective(q.type)) {
            ++objectiveTotal;
            if (m_savedGrades.contains(q.id)) {
                ++objectiveDone;
                earned += m_savedGrades.value(q.id).score;
                max += m_savedGrades.value(q.id).maxScore;
            }
        } else {
            ++subjectiveTotal;
            if (m_savedGrades.contains(q.id) && m_savedGrades.value(q.id).attempted)
                ++subjectiveDone;
        }
    }
    statusBar()->showMessage(
        QStringLiteral("客观题 已交 %1/%2 · 得分 %3/%4    |    主观题 已做 %5/%6（不计分）    |    插件 %7 个")
            .arg(objectiveDone).arg(objectiveTotal)
            .arg(earned, 0, 'g', 2).arg(max, 0, 'g', 2)
            .arg(subjectiveDone).arg(subjectiveTotal)
            .arg(m_plugins.allPlugins().size()));
}

void MainWindow::onFinishSession()
{
    if (m_sessionId <= 0)
        return;
    const PracticeSummary summary = m_dao.finishSession(m_sessionId);
    m_sessionFinished = true;
    showResult(summary);
}

void MainWindow::showResult(const PracticeSummary &summary)
{
    const QString text =
        QStringLiteral("练习结束（成绩仅统计客观题）\n\n"
                       "客观题：%1 题，答对 %2 题，得分 %3 / %4（百分制 %5%%）\n"
                       "主观题：%6 题，已做过 %7 题（不计分，仅记录是否做过）\n")
            .arg(summary.objectiveTotal).arg(summary.objectiveCorrect)
            .arg(summary.earnedScore, 0, 'g', 2).arg(summary.maxScore, 0, 'g', 2)
            .arg(summary.score, 0, 'f', 1)
            .arg(summary.subjectiveTotal).arg(summary.subjectiveAttempted);
    QMessageBox::information(this, QStringLiteral("练习成绩"), text);
}

void MainWindow::onAddQuestion()
{
    QDialog dlg(this);
    dlg.setWindowTitle(QStringLiteral("手动添加题目"));
    auto *form = new QFormLayout(&dlg);
    auto *typeCombo = new QComboBox(&dlg);
    for (int i = 0; i < kTypeFilterNames.size() - 1; ++i)
        typeCombo->addItem(kTypeFilterNames.at(i + 1), static_cast<int>(kTypeFilterValues.at(i)));
    auto *stemEdit = new QTextEdit(&dlg);
    stemEdit->setMaximumHeight(90);
    auto *optionsEdit = new QTextEdit(&dlg);
    optionsEdit->setMaximumHeight(90);
    optionsEdit->setPlaceholderText(QStringLiteral("每行一个选项（单选/多选/判断）"));
    auto *answerEdit = new QLineEdit(&dlg);
    answerEdit->setPlaceholderText(QStringLiteral("客观题正确选项下标，如 0 或 0,2；填空每空用 | 分隔可接受写法"));
    auto *refEdit = new QTextEdit(&dlg);
    refEdit->setMaximumHeight(90);
    refEdit->setPlaceholderText(QStringLiteral("主观题参考答案/评分要点（纯文本 LaTeX）"));
    auto *analysisEdit = new QTextEdit(&dlg);
    analysisEdit->setMaximumHeight(90);
    auto *scoreEdit = new QLineEdit(QStringLiteral("1.0"), &dlg);

    form->addRow(QStringLiteral("题型"), typeCombo);
    form->addRow(QStringLiteral("题干"), stemEdit);
    form->addRow(QStringLiteral("选项"), optionsEdit);
    form->addRow(QStringLiteral("客观题答案"), answerEdit);
    form->addRow(QStringLiteral("主观题参考答案"), refEdit);
    form->addRow(QStringLiteral("解析"), analysisEdit);
    form->addRow(QStringLiteral("分值"), scoreEdit);

    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dlg);
    form->addRow(buttons);
    connect(buttons, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);

    if (dlg.exec() != QDialog::Accepted)
        return;

    Question q;
    q.bankId = m_bankCombo->currentData().toInt();
    q.type = static_cast<QuestionType>(typeCombo->currentData().toInt());
    q.stem = stemEdit->toPlainText().trimmed();
    if (q.stem.isEmpty()) {
        QMessageBox::warning(this, QStringLiteral("输入错误"), QStringLiteral("题干不能为空"));
        return;
    }
    q.options = optionsEdit->toPlainText().split(QLatin1Char('\n'), Qt::SkipEmptyParts);
    for (QString &opt : q.options) opt = opt.trimmed();
    q.referenceAnswer = refEdit->toPlainText().trimmed();
    q.analysis = analysisEdit->toPlainText().trimmed();
    q.score = scoreEdit->text().toDouble();

    if (q.type == QuestionType::Judge && q.options.size() < 2)
        q.options = QStringList{ QStringLiteral("正确"), QStringLiteral("错误") };

    if (isObjective(q.type)) {
        if (q.type == QuestionType::FillBlank) {
            q.blankAnswers = answerEdit->text().split(QLatin1Char('|'), Qt::SkipEmptyParts);
        } else {
            const QStringList parts = answerEdit->text().split(QLatin1Char(','), Qt::SkipEmptyParts);
            for (const QString &p : parts) {
                bool ok = false;
                const int idx = p.trimmed().toInt(&ok);
                if (ok && idx >= 0 && idx < q.options.size())
                    q.correctOptions.append(idx);
            }
        }
        std::sort(q.correctOptions.begin(), q.correctOptions.end());
        q.score = qMax(0.1, q.score);
    } else {
        q.score = 0.0;   // 主观题不计分
    }

    QString err;
    if (!m_dao.insertQuestion(q, nullptr, &err)) {
        QMessageBox::critical(this, QStringLiteral("保存失败"), err);
        return;
    }
    reloadQuestionList();
}

void MainWindow::onImportDocument()
{
    if (!m_plugins.documentParser()) {
        QMessageBox::warning(this, QStringLiteral("导入文档"),
                             QStringLiteral("未加载文档解析插件（parser.mineru），无法导入。"));
        return;
    }
    ImportDialog dialog(m_plugins.documentParser(), m_plugins.questionExtractor(), m_dao, this);
    dialog.exec();
    reloadBankList();
    m_sessionId = m_dao.startSession(m_dao.defaultBankId());
    m_savedAnswers.clear();
    m_savedGrades.clear();
    m_sessionFinished = false;
}

void MainWindow::onConfigureToken()
{
    AppConfig config;
    bool ok = false;
    const QString token = QInputDialog::getText(this, QStringLiteral("MinerU Token"),
                                                QStringLiteral("输入 MinerU API Token（也可设置环境变量 MINERU_TOKEN，环境变量优先）："),
                                                QLineEdit::Password, config.mineruToken(), &ok);
    if (ok)
        config.setMineruToken(token);
}

void MainWindow::onAboutPlugins()
{
    QStringList lines;
    lines << QStringLiteral("已加载插件：");
    for (IPlugin *p : m_plugins.allPlugins())
        lines << QStringLiteral("  - %1 (%2) : %3").arg(p->pluginId(), p->pluginKind(), p->displayName());
    if (m_plugins.allPlugins().isEmpty())
        lines << QStringLiteral("  （无）");
    QMessageBox::information(this, QStringLiteral("插件信息"), lines.join(QLatin1Char('\n')));
}

} // namespace qe
