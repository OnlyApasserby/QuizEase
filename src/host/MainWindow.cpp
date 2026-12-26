#include "host/MainWindow.h"

#include "core/AppConfig.h"
#include "core/QuestionLink.h"
#include "host/BankManagerDialog.h"
#include "host/BrowserLauncher.h"
#include "host/ImportDialog.h"
#include "host/PaperDialog.h"
#include "host/StatisticsDialog.h"
#include "host/WrongBookDialog.h"

#include <QAction>
#include <QApplication>
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFile>
#include <QFileDialog>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QInputDialog>
#include <QKeySequence>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMenuBar>
#include <QMessageBox>
#include <QPushButton>
#include <QScrollArea>
#include <QSignalBlocker>
#include <QSplitter>
#include <QDebug>
#include <QStatusBar>
#include <QTextEdit>
#include <QTimer>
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

    // 左侧：题库 / 搜索 / 题型筛选 / 题目列表
    auto *bankLabel = new QLabel(QStringLiteral("题库"), this);
    m_bankCombo = new QComboBox(this);
    m_typeCombo = new QComboBox(this);
    m_typeCombo->addItems(kTypeFilterNames);
    m_searchEdit = new QLineEdit(this);
    m_searchEdit->setPlaceholderText(QStringLiteral("搜索题目（题干/选项/答案/标签）…"));
    m_questionList = new QListWidget(this);

    auto *leftLayout = new QVBoxLayout;
    leftLayout->addWidget(bankLabel);
    leftLayout->addWidget(m_bankCombo);
    leftLayout->addWidget(new QLabel(QStringLiteral("题目搜索"), this));
    leftLayout->addWidget(m_searchEdit);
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
    m_saveDraftButton = new QPushButton(QStringLiteral("保存作答"), this);
    m_submitButton = new QPushButton(QStringLiteral("提交本题"), this);
    m_finishButton = new QPushButton(QStringLiteral("结束练习并查看成绩"), this);
    prevNext->addWidget(m_prevButton);
    prevNext->addWidget(m_nextButton);
    prevNext->addStretch(1);
    prevNext->addWidget(m_saveDraftButton);
    prevNext->addWidget(m_submitButton);
    prevNext->addWidget(m_finishButton);

    m_examLabel = new QLabel(this);
    m_examLabel->setWordWrap(true);
    m_examLabel->setVisible(false);

    auto *rightLayout = new QVBoxLayout;
    rightLayout->addWidget(stemBox);
    rightLayout->addWidget(m_examLabel);
    rightLayout->addWidget(new QLabel(QStringLiteral("作答区"), this));
    rightLayout->addWidget(answerScroll, 1);
    rightLayout->addWidget(m_feedbackLabel);

    auto *selfRow = new QHBoxLayout;
    m_selfLabel = new QLabel(QStringLiteral("主观题自评"), this);
    m_selfCombo = new QComboBox(this);
    m_selfCombo->addItem(QStringLiteral("未自评"), -1);
    m_selfCombo->addItem(QStringLiteral("未掌握"), 0);
    m_selfCombo->addItem(QStringLiteral("部分掌握"), 1);
    m_selfCombo->addItem(QStringLiteral("已掌握"), 2);
    selfRow->addWidget(m_selfLabel);
    selfRow->addWidget(m_selfCombo);
    selfRow->addWidget(new QLabel(QStringLiteral("（仅记录自评，不计入总成绩；自评「未掌握」会收入错题本）"), this), 1);
    rightLayout->addLayout(selfRow);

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
    bankMenu->addAction(QStringLiteral("管理题库（新增/修改/删除/搜索）…"), this, &MainWindow::onManageBanks);
    bankMenu->addAction(QStringLiteral("抽题组卷（模板）…"), this, &MainWindow::onAssemblePaper);
    m_exitPaperAction = bankMenu->addAction(QStringLiteral("结束组卷练习"), this, &MainWindow::onExitPaper);
    bankMenu->addSeparator();
    bankMenu->addAction(QStringLiteral("手动添加题目"), this, &MainWindow::onAddQuestion);
    bankMenu->addAction(QStringLiteral("导入文档（MinerU）"), this, &MainWindow::onImportDocument);
    bankMenu->addSeparator();
    bankMenu->addAction(QStringLiteral("导入题库（JSON）…"), this, &MainWindow::onImportBank);
    bankMenu->addAction(QStringLiteral("导出当前题库（JSON）…"), this, &MainWindow::onExportBank);
    bankMenu->addSeparator();
    bankMenu->addAction(QStringLiteral("重新开始当前题库"), this, &MainWindow::onRestartSession);
    bankMenu->addAction(QStringLiteral("结束练习并查看成绩"), this, &MainWindow::onFinishSession);

    auto *wrongMenu = menuBar()->addMenu(QStringLiteral("错题本"));
    wrongMenu->addAction(QStringLiteral("打开错题本管理（分类/标签）…"), this, &MainWindow::onOpenWrongBook);
    m_wrongOnlyAction = wrongMenu->addAction(QStringLiteral("只显示错题（错题练习）"));
    m_wrongOnlyAction->setCheckable(true);
    connect(m_wrongOnlyAction, &QAction::triggered, this, &MainWindow::onToggleWrongOnly);
    wrongMenu->addAction(QStringLiteral("将当前题移出错题本"), this, &MainWindow::onRemoveWrongQuestion);

    auto *settingsMenu = menuBar()->addMenu(QStringLiteral("设置"));
    settingsMenu->addAction(QStringLiteral("MinerU Token"), this, &MainWindow::onConfigureToken);
    settingsMenu->addAction(QStringLiteral("插件信息"), this, &MainWindow::onAboutPlugins);
    settingsMenu->addSeparator();
    settingsMenu->addAction(QStringLiteral("练习统计"), this, &MainWindow::onShowStatistics);

    auto *webMenu = menuBar()->addMenu(QStringLiteral("网页提问"));
    m_webAskAction = webMenu->addAction(QStringLiteral("在 DeepSeek 网页端提问当前题"));
    m_webAskAction->setShortcut(QKeySequence(QStringLiteral("Ctrl+Shift+Q")));
    connect(m_webAskAction, &QAction::triggered, this, &MainWindow::onWebAsk);
    m_webAskAction->setEnabled(false);

    m_paperTimer = new QTimer(this);
    m_paperTimer->setInterval(1000);
    connect(m_paperTimer, &QTimer::timeout, this, &MainWindow::onPaperTick);

    m_autosaveTimer = new QTimer(this);
    m_autosaveTimer->setSingleShot(true);
    m_autosaveTimer->setInterval(300);
    connect(m_autosaveTimer, &QTimer::timeout, this, &MainWindow::persistCurrentPaperDraft);

    connect(m_bankCombo, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, &MainWindow::onBankChanged);
    connect(m_typeCombo, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, &MainWindow::onTypeFilterChanged);
    connect(m_searchEdit, &QLineEdit::textChanged, this, &MainWindow::onSearchChanged);
    connect(m_questionList, &QListWidget::currentRowChanged, this, &MainWindow::onQuestionSelected);
    connect(m_prevButton, &QPushButton::clicked, this, &MainWindow::onPrev);
    connect(m_nextButton, &QPushButton::clicked, this, &MainWindow::onNext);
    connect(m_submitButton, &QPushButton::clicked, this, &MainWindow::onSubmit);
    connect(m_saveDraftButton, &QPushButton::clicked, this, &MainWindow::onSavePaperDraft);
    connect(m_finishButton, &QPushButton::clicked, this, &MainWindow::onFinishSession);
    connect(m_selfCombo, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, &MainWindow::onSelfAssessmentChanged);

    updatePaperUi();
    reloadBankList();
    if (m_bankCombo->count() > 0)
        beginOrResumeSession(m_bankCombo->currentData().toInt());
    else
        reloadQuestionList();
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
}

void MainWindow::beginOrResumeSession(int bankId)
{
    m_paperTimer->stop();
    m_autosaveTimer->stop();
    m_paperDeadline = QDateTime();
    m_paperTimeLimitSeconds = 0;

    m_sessionId = m_dao.startOrResumeSession(bankId);
    m_savedAnswers.clear();
    m_savedGrades.clear();
    m_selfAssessments.clear();
    m_sessionFinished = false;
    m_paperQuestionIds.clear();
    m_paperTitle.clear();

    if (m_sessionId > 0) {
        m_paperQuestionIds = m_dao.sessionPaperQuestionIds(m_sessionId);
        m_paperTitle = m_dao.sessionPaperTitle(m_sessionId);
        if (!m_paperQuestionIds.isEmpty()) {
            // 组卷模式：恢复草稿答案与时间限制，未最终提交前不评分
            m_paperTimeLimitSeconds = m_dao.sessionPaperTimeLimit(m_sessionId);
            const QString started = m_dao.sessionPaperStartedAt(m_sessionId);
            QDateTime start = QDateTime::fromString(started, QStringLiteral("yyyy-MM-dd HH:mm:ss"));
            if (!start.isValid())
                start = QDateTime::currentDateTime();
            m_paperDeadline = start.addSecs(m_paperTimeLimitSeconds);
            m_savedAnswers = m_dao.paperDrafts(m_sessionId);
        } else {
            const QList<SessionRecord> records = m_dao.sessionRecords(m_sessionId);
            for (const SessionRecord &rec : records) {
                m_savedAnswers.insert(rec.questionId, rec.answer);
                m_savedGrades.insert(rec.questionId, rec.grade);
                if (rec.selfAssessment >= 0)
                    m_selfAssessments.insert(rec.questionId, rec.selfAssessment);
            }
        }
    }
    const int resumeId = m_sessionId > 0 ? m_dao.lastQuestion(m_sessionId) : 0;
    m_loadingQuestion = true;
    reloadQuestionList();
    m_loadingQuestion = false;

    int resumeRow = 0;
    if (resumeId > 0) {
        for (int i = 0; i < m_questions.size(); ++i) {
            if (m_questions.at(i).id == resumeId) {
                resumeRow = i;
                break;
            }
        }
    }
    if (!m_questions.isEmpty()) {
        if (m_questionList->currentRow() == resumeRow)
            showQuestionAt(resumeRow);
        else
            m_questionList->setCurrentRow(resumeRow);
        if (m_currentIndex >= 0 && m_currentIndex < m_questions.size() && m_sessionId > 0)
            m_dao.saveLastQuestion(m_sessionId, m_questions.at(m_currentIndex).id);
    }
    updatePaperUi();
    if (isPaperMode() && m_paperTimeLimitSeconds > 0) {
        m_paperTimer->start();
        const int sid = m_sessionId;
        QTimer::singleShot(0, this, [this, sid]() {
            if (m_sessionId == sid && isPaperMode() && m_paperTimeLimitSeconds > 0
                && QDateTime::currentDateTime() >= m_paperDeadline)
                onPaperTick();
        });
    }
}

void MainWindow::onBankChanged(int)
{
    m_wrongOnly = false;
    if (m_wrongOnlyAction) {
        const QSignalBlocker blocker(m_wrongOnlyAction);
        m_wrongOnlyAction->setChecked(false);
    }
    beginOrResumeSession(m_bankCombo->currentData().toInt());
}

void MainWindow::onTypeFilterChanged(int)
{
    reloadQuestionList();
}

void MainWindow::onSearchChanged(const QString &)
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
    const QString keyword = m_searchEdit ? m_searchEdit->text().trimmed() : QString();
    QList<Question> loaded;
    if (!m_paperQuestionIds.isEmpty()) {
        // 组卷模式：按试卷题号顺序加载，再应用题型/关键词筛选
        for (int id : m_paperQuestionIds) {
            const Question q = m_dao.questionById(id);
            if (!q.isValid())
                continue;
            if (filter && q.type != type)
                continue;
            if (!keyword.isEmpty()) {
                const QString haystack = q.stem + QLatin1Char('\n') + q.options.join(QLatin1Char('\n'))
                                         + QLatin1Char('\n') + q.referenceAnswer + QLatin1Char('\n')
                                         + q.analysis + QLatin1Char('\n') + q.tags.join(QLatin1Char(','));
                if (!haystack.contains(keyword, Qt::CaseInsensitive))
                    continue;
            }
            loaded.append(q);
        }
    } else {
        loaded = m_dao.searchQuestions(bankId, keyword, type, filter);
    }

    m_wrongCounts.clear();
    for (const WrongQuestionInfo &info : m_dao.wrongQuestions())
        m_wrongCounts.insert(info.questionId, info.wrongCount);
    if (m_wrongOnly) {
        QList<Question> filtered;
        for (const Question &q : loaded) {
            if (m_wrongCounts.contains(q.id))
                filtered.append(q);
        }
        loaded = filtered;
    }
    m_questions = loaded;

    for (int i = 0; i < m_questions.size(); ++i) {
        const Question &q = m_questions.at(i);
        QString mark;
        if (isPaperMode()) {
            mark = m_savedAnswers.contains(q.id) ? QStringLiteral("✎ ") : QString();
        } else if (m_savedGrades.contains(q.id)) {
            mark = isObjective(q.type)
                       ? (m_savedGrades.value(q.id).correct ? QStringLiteral("✓ ") : QStringLiteral("✗ "))
                       : QStringLiteral("✓ ");
        }
        const QString wrongMark = m_wrongCounts.contains(q.id)
                                      ? QStringLiteral("★[错题x%1] ").arg(m_wrongCounts.value(q.id))
                                      : QString();
        m_questionList->addItem(QStringLiteral("%1%2%3. [%4] %5")
                                    .arg(mark, wrongMark).arg(i + 1)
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
    updatePaperUi();
    if (index < 0 || index >= m_questions.size()) {
        m_stemLabel->clear();
        m_typeBadge->clear();
        m_submitButton->setEnabled(false);
        updateSelfAssessmentUi(Question());
        updateWebAskAction();
        return;
    }

    const Question &q = m_questions.at(index);
    if (!m_loadingQuestion && m_sessionId > 0)
        m_dao.saveLastQuestion(m_sessionId, q.id);
    m_typeBadge->setText(QStringLiteral("%1  ·  分值 %2  ·  难度 %3")
                             .arg(questionTypeDisplayName(q.type))
                             .arg(isObjective(q.type) ? QString::number(q.score, 'g', 2)
                                                      : QStringLiteral("不计分"))
                             .arg(q.difficulty));
    m_stemLabel->setText(q.stem);
    m_submitButton->setEnabled(true);
    updateSelfAssessmentUi(q);

    IQuestionTypePlugin *plugin = m_plugins.questionTypePlugin(q.type);
    if (!plugin) {
        m_feedbackLabel->setText(QStringLiteral("未找到题型插件：%1").arg(questionTypeDisplayName(q.type)));
        updateWebAskAction();
        return;
    }
    m_editor = plugin->createEditor(m_answerContainer);
    m_editor->configure(q);
    m_answerLayout->addWidget(m_editor);

    if (m_savedAnswers.contains(q.id)) {
        m_editor->restoreAnswer(m_savedAnswers.value(q.id));
        if (isPaperMode()) {
            m_feedbackLabel->setText(QStringLiteral("已恢复草稿作答（可继续修改并随时保存）"));
        } else {
            m_editor->setReadOnly(true);
            const GradeResult g = m_savedGrades.value(q.id);
            const QString correct = formatCorrectAnswer(q);
            QString fb = gradeFeedbackText(q, g);
            if (!isObjective(q.type) && m_selfAssessments.contains(q.id)) {
                fb += QStringLiteral("  自评：%1")
                          .arg(m_selfCombo->itemText(m_selfAssessments.value(q.id) + 1));
            } else if (isObjective(q.type) && !correct.isEmpty()) {
                fb += QStringLiteral("  正确答案：%1").arg(correct);
            }
            m_feedbackLabel->setText(fb);
            const QString refHead = (isObjective(q.type) && !correct.isEmpty())
                                        ? QStringLiteral("正确答案：%1\n\n").arg(correct)
                                        : QString();
            m_referenceEdit->setPlainText(
                refHead
                + QStringLiteral("参考答案：%1\n\n解析：%2")
                      .arg(q.referenceAnswer.isEmpty() ? QStringLiteral("（无）") : q.referenceAnswer,
                           q.analysis.isEmpty() ? QStringLiteral("（无）") : q.analysis));
        }
    }
    if (isPaperMode()) {
        connect(m_editor, &AnswerEditor::answerChanged, this, [this, qid = q.id]() {
            if (!isPaperMode() || !m_editor || m_currentIndex < 0
                || m_currentIndex >= m_questions.size()
                || m_questions.at(m_currentIndex).id != qid) {
                return;
            }
            m_savedAnswers.insert(qid, m_editor->collectAnswer());
            if (m_autosaveTimer)
                m_autosaveTimer->start();
        });
    }
    updateWebAskAction();
    updateStatusBar();
}

void MainWindow::updateSelfAssessmentUi(const Question &q)
{
    if (!m_selfLabel || !m_selfCombo)
        return;
    const bool subjective = q.id > 0 && !isObjective(q.type);
    m_selfLabel->setVisible(subjective);
    m_selfCombo->setVisible(subjective);
    if (!subjective)
        return;
    const int level = m_selfAssessments.value(q.id, -1);
    {
        const QSignalBlocker blocker(m_selfCombo);
        m_selfCombo->setCurrentIndex(qBound(0, level + 1, 3));
    }
    m_selfCombo->setEnabled(!isPaperMode() && m_savedGrades.contains(q.id));
}

QString MainWindow::formatCorrectAnswer(const Question &q) const
{
    if (q.type == QuestionType::Judge) {
        if (q.correctOptions.contains(0))
            return QStringLiteral("正确");
        if (q.correctOptions.contains(1))
            return QStringLiteral("错误");
        return QString();
    }
    if (q.type == QuestionType::Single || q.type == QuestionType::Multiple) {
        QStringList parts;
        for (int idx : q.correctOptions) {
            if (idx < 0 || idx >= q.options.size())
                continue;
            const QString letter = QString(QChar(QLatin1Char('A').unicode() + idx));
            const QString opt = q.options.at(idx).trimmed();
            parts.append(opt.isEmpty() ? letter : QStringLiteral("%1. %2").arg(letter, opt));
        }
        return parts.join(QStringLiteral("；"));
    }
    if (q.type == QuestionType::FillBlank)
        return q.blankAnswers.join(QStringLiteral("；"));
    return q.referenceAnswer.trimmed();
}

bool MainWindow::isAnswerProvided(const Question &q, const AnswerValue &a) const
{
    return hasProvidedAnswer(q, a);
}

void MainWindow::updatePaperUi()
{
    const bool paper = isPaperMode();
    if (m_finishButton)
        m_finishButton->setVisible(!paper);
    if (m_saveDraftButton)
        m_saveDraftButton->setVisible(paper);
    if (m_submitButton)
        m_submitButton->setText(paper ? QStringLiteral("提交试卷") : QStringLiteral("提交本题"));
    if (m_examLabel)
        m_examLabel->setVisible(paper);
    if (m_exitPaperAction) {
        m_exitPaperAction->setEnabled(paper);
        m_exitPaperAction->setToolTip(paper ? QStringLiteral("终止当前组卷练习（不记录成绩与错题）")
                                            : QStringLiteral("仅组卷练习进行中可用"));
    }
    if (!paper) {
        if (m_paperTimer)
            m_paperTimer->stop();
        if (m_examLabel)
            m_examLabel->clear();
    } else {
        refreshPaperTimer();
    }
    updateWebAskAction();
}

void MainWindow::refreshPaperTimer()
{
    if (!m_examLabel)
        return;
    if (!isPaperMode()) {
        m_examLabel->clear();
        return;
    }
    QString text = QStringLiteral("组卷：%1（共 %2 题）")
                       .arg(m_paperTitle).arg(m_paperQuestionIds.size());
    if (m_paperTimeLimitSeconds <= 0) {
        text += QStringLiteral(" · 不限时");
    } else {
        qint64 secs = QDateTime::currentDateTime().secsTo(m_paperDeadline);
        if (secs < 0)
            secs = 0;
        const qint64 h = secs / 3600;
        const int m = static_cast<int>((secs % 3600) / 60);
        const int s = static_cast<int>(secs % 60);
        text += QStringLiteral(" · 剩余 %1:%2:%3")
                    .arg(h, 2, 10, QLatin1Char('0'))
                    .arg(m, 2, 10, QLatin1Char('0'))
                    .arg(s, 2, 10, QLatin1Char('0'));
    }
    m_examLabel->setText(text);
}

void MainWindow::persistCurrentPaperDraft()
{
    if (!isPaperMode() || m_sessionId <= 0)
        return;
    if (m_currentIndex < 0 || m_currentIndex >= m_questions.size() || !m_editor)
        return;
    const Question &q = m_questions.at(m_currentIndex);
    const AnswerValue answer = m_editor->collectAnswer();
    m_savedAnswers.insert(q.id, answer);
    m_dao.savePaperDraft(m_sessionId, q.id, answer);
}

void MainWindow::submitPaper(bool timeUp)
{
    if (!isPaperMode() || m_sessionId <= 0)
        return;
    persistCurrentPaperDraft();

    QList<Question> paperQuestions;
    QList<int> missingNumbers;
    for (int i = 0; i < m_paperQuestionIds.size(); ++i) {
        const Question q = m_dao.questionById(m_paperQuestionIds.at(i));
        if (!q.isValid())
            continue;
        paperQuestions.append(q);
        if (!isAnswerProvided(q, m_savedAnswers.value(q.id)))
            missingNumbers.append(i + 1);
    }
    if (!timeUp && !missingNumbers.isEmpty()) {
        QStringList nums;
        for (int n : missingNumbers)
            nums.append(QString::number(n));
        QMessageBox::warning(
            this, QStringLiteral("还有题目未作答"),
            QStringLiteral("还有 %1 题未作答（第 %2 题），请完成全部题目后再提交试卷。")
                .arg(missingNumbers.size()).arg(nums.join(QStringLiteral("、"))));
        const int firstMissingPaperIndex = missingNumbers.first() - 1;
        if (firstMissingPaperIndex >= 0 && firstMissingPaperIndex < m_paperQuestionIds.size()) {
            const int targetId = m_paperQuestionIds.at(firstMissingPaperIndex);
            for (int row = 0; row < m_questions.size(); ++row) {
                if (m_questions.at(row).id == targetId) {
                    if (m_questionList->currentRow() != row)
                        m_questionList->setCurrentRow(row);
                    break;
                }
            }
        }
        return;
    }

    if (m_paperTimer)
        m_paperTimer->stop();
    if (m_autosaveTimer)
        m_autosaveTimer->stop();

    int answeredCount = 0;
    int skippedUnanswered = 0;
    for (const Question &q : paperQuestions) {
        const AnswerValue answer = m_savedAnswers.value(q.id);
        if (!isAnswerProvided(q, answer)) {
            ++skippedUnanswered;
            continue;
        }
        IQuestionTypePlugin *plugin = m_plugins.questionTypePlugin(q.type);
        if (!plugin)
            continue;
        const GradeResult grade = plugin->grade(q, answer);
        m_savedAnswers.insert(q.id, answer);
        m_savedGrades.insert(q.id, grade);
        m_dao.saveAnswer(m_sessionId, q, answer, grade);
        if (isObjective(q.type) && grade.attempted && !grade.correct)
            m_dao.recordWrongQuestion(q.id, QStringLiteral("practice"));
        ++answeredCount;
    }
    m_dao.clearPaperDrafts(m_sessionId);
    const PracticeSummary summary = m_dao.finishSession(m_sessionId);
    m_sessionFinished = true;

    QString note;
    if (timeUp) {
        note = QStringLiteral("作答时间到，已自动提交试卷。已作答 %1 题").arg(answeredCount);
        if (skippedUnanswered > 0)
            note += QStringLiteral("，未作答 %1 题（不计分、不计入错题本）").arg(skippedUnanswered);
        note += QStringLiteral("。");
    }
    showResult(summary, note);
    beginOrResumeSession(m_bankCombo->currentData().toInt());
}

void MainWindow::onSavePaperDraft()
{
    if (!isPaperMode())
        return;
    persistCurrentPaperDraft();
    statusBar()->showMessage(
        QStringLiteral("已保存当前作答（%1）")
            .arg(QDateTime::currentDateTime().toString(QStringLiteral("HH:mm:ss"))),
        3000);
}

void MainWindow::onPaperTick()
{
    if (!isPaperMode() || m_paperTimeLimitSeconds <= 0) {
        if (m_paperTimer)
            m_paperTimer->stop();
        return;
    }
    refreshPaperTimer();
    if (QDateTime::currentDateTime() >= m_paperDeadline) {
        if (m_paperTimer)
            m_paperTimer->stop();
        QMessageBox::information(this, QStringLiteral("作答时间到"),
                                 QStringLiteral("作答时间已到，将自动提交试卷。"));
        submitPaper(true);
    }
}

void MainWindow::updateWebAskAction()
{
    if (!m_webAskAction)
        return;
    // 仅题库练习 / 错题练习可用；组卷考试模式禁用
    const bool allowed = !isPaperMode() && m_currentIndex >= 0
                         && m_currentIndex < m_questions.size()
                         && m_questions.at(m_currentIndex).id > 0;
    m_webAskAction->setEnabled(allowed);
    m_webAskAction->setToolTip(allowed
                                   ? QStringLiteral("将当前题拼接为 DeepSeek 网页提问链接并在浏览器打开")
                                   : QStringLiteral("仅题库练习或错题练习可用（组卷模式不可用）"));
}

void MainWindow::onWebAsk()
{
    if (isPaperMode() || m_currentIndex < 0 || m_currentIndex >= m_questions.size())
        return;
    const Question &q = m_questions.at(m_currentIndex);
    AnswerValue answer;
    if (m_editor)
        answer = m_editor->collectAnswer();
    const QuestionLink link = QuestionLinkBuilder::buildForQuestion(q, &answer);
    if (!link.isValid()) {
        qWarning() << "[WebAsk] 链接生成失败：" << link.reason;
        statusBar()->showMessage(QStringLiteral("网页提问失败：%1").arg(link.reason), 5000);
        return;
    }
    const QString encoded = QString::fromLatin1(link.url.toEncoded());
    QString channel, err;
    if (BrowserLauncher::open(link.url, &channel, &err)) {
        qInfo() << "[WebAsk] 提问文本：" << link.question
                << "；链接：" << encoded << "；通道：" << channel;
        statusBar()->showMessage(QStringLiteral("已在网页端打开提问（%1）").arg(channel), 5000);
    } else {
        qWarning() << "[WebAsk] 打开失败：" << err << "；链接：" << encoded;
        statusBar()->showMessage(QStringLiteral("打开网页提问失败：%1").arg(err), 5000);
    }
}

void MainWindow::onQuestionSelected(int row)
{
    if (!m_loadingQuestion && isPaperMode() && row != m_currentIndex)
        persistCurrentPaperDraft();
    showQuestionAt(row);
}

void MainWindow::onSubmit()
{
    if (isPaperMode()) {
        submitPaper(false);
        return;
    }
    if (m_currentIndex < 0 || m_currentIndex >= m_questions.size() || !m_editor)
        return;
    const Question &q = m_questions.at(m_currentIndex);
    IQuestionTypePlugin *plugin = m_plugins.questionTypePlugin(q.type);
    if (!plugin)
        return;

    const AnswerValue answer = m_editor->collectAnswer();
    if ((q.type == QuestionType::Single || q.type == QuestionType::Multiple
         || q.type == QuestionType::Judge)
        && answer.selected.isEmpty()) {
        // EX2：选择题/判断题未选择时提示作答，不直接判错/记错题
        m_feedbackLabel->setText(QStringLiteral("请先选择答案后再提交。"));
        QMessageBox::information(this, QStringLiteral("请作答"),
                                 QStringLiteral("当前选择题/判断题尚未选择答案，请先作答后再提交。"));
        return;
    }
    const GradeResult grade = plugin->grade(q, answer);
    m_savedAnswers.insert(q.id, answer);
    m_savedGrades.insert(q.id, grade);
    if (m_sessionId > 0)
        m_dao.saveAnswer(m_sessionId, q, answer, grade);

    const QString correct = formatCorrectAnswer(q);
    QString feedback = gradeFeedbackText(q, grade);
    if (isObjective(q.type) && !correct.isEmpty())
        feedback += QStringLiteral("  正确答案：%1").arg(correct);
    m_feedbackLabel->setText(feedback);
    const QString refHead = (isObjective(q.type) && !correct.isEmpty())
                                ? QStringLiteral("正确答案：%1\n\n").arg(correct)
                                : QString();
    m_referenceEdit->setPlainText(
        refHead
        + QStringLiteral("参考答案：%1\n\n解析：%2")
              .arg(q.referenceAnswer.isEmpty() ? QStringLiteral("（无）") : q.referenceAnswer,
                   q.analysis.isEmpty() ? QStringLiteral("（无）") : q.analysis));
    m_editor->setReadOnly(true);

    if (isObjective(q.type)) {
        if (grade.attempted && !grade.correct)
            m_dao.recordWrongQuestion(q.id, QStringLiteral("practice"));
    } else {
        updateSelfAssessmentUi(q);
    }

    const int currentId = q.id;
    reloadQuestionList();
    for (int i = 0; i < m_questions.size(); ++i) {
        if (m_questions.at(i).id == currentId) {
            m_questionList->setCurrentRow(i);
            break;
        }
    }
    updateStatusBar();
}

void MainWindow::onSelfAssessmentChanged(int index)
{
    if (m_loadingQuestion || m_currentIndex < 0 || m_currentIndex >= m_questions.size())
        return;
    const Question &q = m_questions.at(m_currentIndex);
    if (isObjective(q.type) || !m_savedGrades.contains(q.id) || !m_selfCombo)
        return;
    const int level = m_selfCombo->itemData(index).toInt();
    if (level < 0)
        return;
    m_selfAssessments.insert(q.id, level);
    if (m_sessionId > 0)
        m_dao.saveSelfAssessment(m_sessionId, q.id, level);
    if (level == 0)
        m_dao.recordWrongQuestion(q.id, QStringLiteral("assessment"));

    const GradeResult g = m_savedGrades.value(q.id);
    m_feedbackLabel->setText(gradeFeedbackText(q, g)
                             + QStringLiteral("  自评：%1").arg(m_selfCombo->itemText(index)));
}

QString MainWindow::gradeFeedbackText(const Question &q, const GradeResult &g) const
{
    if (!g.isObjective) {
        return QStringLiteral("【主观题】%1（不计入总成绩）")
            .arg(g.attempted ? QStringLiteral("已做过") : QStringLiteral("未作答"));
    }
    const QString feedback = g.feedback.isEmpty()
                                 ? (g.correct ? QStringLiteral("正确") : QStringLiteral("错误"))
                                 : g.feedback;
    return QStringLiteral("【客观题】%1  得分 %2 / %3")
        .arg(feedback).arg(g.score, 0, 'g', 2).arg(g.maxScore, 0, 'g', 2);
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
    const QString paperPrefix = m_paperQuestionIds.isEmpty()
                                    ? QString()
                                    : QStringLiteral("组卷「%1」(%2题)    |    ")
                                          .arg(m_paperTitle).arg(m_paperQuestionIds.size());
    statusBar()->showMessage(
        paperPrefix
            + QStringLiteral("客观题 已交 %1/%2 · 得分 %3/%4    |    主观题 已做 %5/%6（不计分）    |    插件 %7 个")
                  .arg(objectiveDone).arg(objectiveTotal)
                  .arg(earned, 0, 'g', 2).arg(max, 0, 'g', 2)
                  .arg(subjectiveDone).arg(subjectiveTotal)
                  .arg(m_plugins.allPlugins().size()));
}

void MainWindow::onFinishSession()
{
    if (isPaperMode()) {
        QMessageBox::information(
            this, QStringLiteral("组卷练习进行中"),
            QStringLiteral("组卷练习需完成全部题目并点击「提交试卷」，或等待作答时间结束后自动结束。"));
        return;
    }
    if (m_sessionId <= 0)
        return;
    const PracticeSummary summary = m_dao.finishSession(m_sessionId);
    m_sessionFinished = true;
    showResult(summary);
    // 本次会话已归档，结束后自动开启新会话，避免后续作答写入已归档会话
    beginOrResumeSession(m_bankCombo->currentData().toInt());
}

void MainWindow::onToggleWrongOnly(bool enabled)
{
    m_wrongOnly = enabled;
    reloadQuestionList();
    if (m_wrongOnly)
        statusBar()->showMessage(QStringLiteral("错题练习模式：仅显示错题本中的题目（共 %1 题）")
                                     .arg(m_questions.size()));
}

void MainWindow::onRemoveWrongQuestion()
{
    if (m_currentIndex < 0 || m_currentIndex >= m_questions.size())
        return;
    const int id = m_questions.at(m_currentIndex).id;
    m_dao.removeWrongQuestion(id);
    reloadQuestionList();
}

void MainWindow::onRestartSession()
{
    if (isPaperMode()) {
        QMessageBox::information(
            this, QStringLiteral("组卷练习进行中"),
            QStringLiteral("组卷练习进行中，不能重新开始；请完成全部题目并提交试卷，或等待作答时间结束。"));
        return;
    }
    if (m_sessionId > 0)
        m_dao.finishSession(m_sessionId);
    beginOrResumeSession(m_bankCombo->currentData().toInt());
}

void MainWindow::onShowStatistics()
{
    StatisticsDialog dialog(m_dao.statistics(), this);
    dialog.exec();
}

void MainWindow::onManageBanks()
{
    const int previousBankId = m_bankCombo->currentData().toInt();
    BankManagerDialog dialog(m_dao, this);
    dialog.exec();

    reloadBankList();
    int index = m_bankCombo->findData(previousBankId);
    if (index < 0) {
        // 当前题库已被删除：归档其会话并切到剩余题库
        if (m_sessionId > 0)
            m_dao.finishSession(m_sessionId);
        index = 0;
    }
    if (index < 0 || m_bankCombo->count() == 0) {
        m_sessionId = 0;
        reloadQuestionList();
        return;
    }
    {
        const QSignalBlocker blocker(m_bankCombo);
        m_bankCombo->setCurrentIndex(index);
    }
    beginOrResumeSession(m_bankCombo->currentData().toInt());
}

void MainWindow::onAssemblePaper()
{
    if (isPaperMode()) {
        QMessageBox::information(
            this, QStringLiteral("抽题组卷"),
            QStringLiteral("当前组卷练习尚未结束，请先完成并提交试卷，或等待作答时间结束。"));
        return;
    }
    if (m_bankCombo->count() == 0)
        return;
    const int bankId = m_bankCombo->currentData().toInt();
    PaperDialog dialog(m_dao, bankId, this);
    if (dialog.exec() != QDialog::Accepted)
        return;
    const QList<PaperTemplateItem> selections = dialog.selections();
    QList<int> ids;
    QStringList shortages;
    for (const PaperTemplateItem &item : selections) {
        const QList<Question> sampled = m_dao.sampleQuestions(bankId, item.type, item.count);
        if (sampled.size() < item.count) {
            shortages << QStringLiteral("%1：需要 %2 道，实际仅 %3 道")
                             .arg(questionTypeDisplayName(item.type))
                             .arg(item.count).arg(sampled.size());
        }
        for (const Question &q : sampled)
            ids.append(q.id);
    }
    if (ids.isEmpty()) {
        QMessageBox::warning(this, QStringLiteral("抽题组卷"),
                             QStringLiteral("题库中没有可抽取的题目，请先导入或添加题目。"));
        return;
    }

    if (m_sessionId > 0)
        m_dao.finishSession(m_sessionId);
    m_wrongOnly = false;
    if (m_wrongOnlyAction) {
        const QSignalBlocker blocker(m_wrongOnlyAction);
        m_wrongOnlyAction->setChecked(false);
    }
    {
        const QSignalBlocker blocker(m_typeCombo);
        m_typeCombo->setCurrentIndex(0);
    }
    if (m_searchEdit) {
        const QSignalBlocker blocker(m_searchEdit);
        m_searchEdit->clear();
    }

    const int newSession = m_dao.startSession(bankId);
    if (newSession <= 0) {
        QMessageBox::warning(this, QStringLiteral("抽题组卷"), QStringLiteral("创建练习会话失败。"));
        return;
    }
    m_dao.saveSessionPaper(newSession, dialog.paperTitle(), ids, dialog.timeLimitSeconds());
    beginOrResumeSession(bankId);

    if (!shortages.isEmpty()) {
        QMessageBox::information(
            this, QStringLiteral("抽题组卷"),
            QStringLiteral("部分题型题量不足，已按实际可用数量抽取：\n%1")
                .arg(shortages.join(QLatin1Char('\n'))));
    }
}

void MainWindow::onExitPaper()
{
    if (!isPaperMode())
        return;
    const QMessageBox::StandardButton choice = QMessageBox::question(
        this, QStringLiteral("终止练习"), QStringLiteral("是否要终止练习"),
        QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
    if (choice != QMessageBox::Yes)
        return;

    if (m_paperTimer)
        m_paperTimer->stop();
    if (m_autosaveTimer)
        m_autosaveTimer->stop();
    const int bankId = m_bankCombo->currentData().toInt();
    if (m_sessionId > 0)
        m_dao.abandonSession(m_sessionId);

    // 丢弃组卷草稿与内存作答：不评分、不写 practice_answers、不记录错题
    m_savedAnswers.clear();
    m_savedGrades.clear();
    m_selfAssessments.clear();
    m_paperQuestionIds.clear();
    m_paperTitle.clear();
    m_sessionId = 0;
    beginOrResumeSession(bankId);
    statusBar()->showMessage(QStringLiteral("已终止组卷练习，未记录成绩与错题"), 5000);
}

void MainWindow::onOpenWrongBook()
{
    WrongBookDialog dialog(m_dao, this);
    dialog.exec();
    reloadQuestionList();
}

void MainWindow::showResult(const PracticeSummary &summary, const QString &note)
{
    const QString text =
        (note.isEmpty() ? QString() : note + QStringLiteral("\n\n"))
        + QStringLiteral("练习结束（成绩仅统计客观题）\n\n"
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
    if (isPaperMode()) {
        QMessageBox::information(
            this, QStringLiteral("组卷练习进行中"),
            QStringLiteral("组卷练习进行中，请先完成并提交试卷，或等待作答时间结束。"));
        return;
    }
    if (!m_plugins.documentParser()) {
        QMessageBox::warning(this, QStringLiteral("导入文档"),
                             QStringLiteral("未加载文档解析插件（parser.mineru），无法导入。"));
        return;
    }
    ImportDialog dialog(m_plugins.documentParser(), m_plugins.questionExtractor(), m_dao, this);
    dialog.exec();
    if (m_sessionId > 0)
        m_dao.finishSession(m_sessionId);
    reloadBankList();
    m_wrongOnly = false;
    if (m_wrongOnlyAction) {
        const QSignalBlocker blocker(m_wrongOnlyAction);
        m_wrongOnlyAction->setChecked(false);
    }
    if (m_bankCombo->count() > 0)
        beginOrResumeSession(m_bankCombo->currentData().toInt());
}

void MainWindow::onExportBank()
{
    if (m_bankCombo->count() == 0)
        return;
    const int bankId = m_bankCombo->currentData().toInt();
    const QString bankName = m_bankCombo->currentText();
    QString err;
    const QString json = m_dao.exportBankJson(bankId, &err);
    if (json.isEmpty()) {
        QMessageBox::critical(this, QStringLiteral("导出失败"), err);
        return;
    }
    const QString path = QFileDialog::getSaveFileName(
        this, QStringLiteral("导出当前题库"),
        QStringLiteral("%1.json").arg(bankName), QStringLiteral("QuizEase 题库 (*.json)"));
    if (path.isEmpty())
        return;
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        QMessageBox::critical(this, QStringLiteral("导出失败"),
                              QStringLiteral("无法写入文件：%1\n%2").arg(path, file.errorString()));
        return;
    }
    file.write(json.toUtf8());
    file.close();
    const int count = m_dao.questions(bankId).size();
    m_dao.recordImport(path, QStringLiteral("json"), 0, count, QStringLiteral("export"),
                       QStringLiteral("导出题库"));
    QMessageBox::information(this, QStringLiteral("导出成功"),
                             QStringLiteral("已导出 %1 道题目到：\n%2").arg(count).arg(path));
}

void MainWindow::onImportBank()
{
    if (m_bankCombo->count() == 0)
        return;
    const QString path = QFileDialog::getOpenFileName(
        this, QStringLiteral("导入题库"), QString(), QStringLiteral("QuizEase 题库 (*.json);;所有文件 (*.*)"));
    if (path.isEmpty())
        return;
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        QMessageBox::critical(this, QStringLiteral("导入失败"),
                              QStringLiteral("无法读取文件：%1\n%2").arg(path, file.errorString()));
        return;
    }
    const QString json = QString::fromUtf8(file.readAll());
    file.close();

    const int bankId = m_bankCombo->currentData().toInt();
    int imported = 0, skipped = 0;
    QString err;
    if (!m_dao.importBankJson(json, bankId, &imported, &skipped, &err)) {
        QMessageBox::critical(this, QStringLiteral("导入失败"), err);
        return;
    }
    m_dao.recordImport(path, QStringLiteral("json"), 0, imported, QStringLiteral("ok"),
                       QStringLiteral("跳过 %1 道").arg(skipped));
    const int currentId = (m_currentIndex >= 0 && m_currentIndex < m_questions.size())
                              ? m_questions.at(m_currentIndex).id
                              : 0;
    reloadQuestionList();
    for (int i = 0; i < m_questions.size(); ++i) {
        if (m_questions.at(i).id == currentId) {
            m_questionList->setCurrentRow(i);
            break;
        }
    }
    QMessageBox::information(
        this, QStringLiteral("导入完成"),
        QStringLiteral("成功导入 %1 道题目，跳过重复或无效题目 %2 道。").arg(imported).arg(skipped));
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
