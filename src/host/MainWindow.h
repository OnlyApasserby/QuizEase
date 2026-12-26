#pragma once
// ============================================================================
//  MainWindow —— 宿主主窗口
//  职责：题库浏览、练习会话调度、通过插件契约渲染作答控件与判分。
//  约束：不硬编码具体题型控件，全部经 IQuestionTypePlugin 获取。
// ============================================================================
#include "api/ianswerwidget.h"
#include "api/qe_types.h"
#include "core/QuestionDao.h"
#include "host/PluginManager.h"

#include <QMainWindow>
#include <QDateTime>
#include <QList>
#include <QMap>
#include <QString>

class QAction;
class QComboBox;
class QLabel;
class QLineEdit;
class QListWidget;
class QPushButton;
class QScrollArea;
class QStackedWidget;
class QTextEdit;
class QTimer;
class QVBoxLayout;

namespace qe {

class MainWindow : public QMainWindow
{
    Q_OBJECT
public:
    explicit MainWindow(PluginManager &plugins, QuestionDao &dao,
                        QWidget *parent = nullptr);

private slots:
    void onBankChanged(int index);
    void onTypeFilterChanged(int index);
    void onQuestionSelected(int row);
    void onSubmit();
    void onPrev();
    void onNext();
    void onShowAnswer();
    void onAddQuestion();
    void onImportDocument();
    void onExportBank();
    void onImportBank();
    void onConfigureToken();
    void onFinishSession();
    void onAboutPlugins();
    void onSelfAssessmentChanged(int index);
    void onToggleWrongOnly(bool enabled);
    void onRemoveWrongQuestion();
    void onOpenWrongBook();
    void onRestartSession();
    void onShowStatistics();
    void onManageBanks();
    void onAssemblePaper();
    void onExitPaper();
    void onSearchChanged(const QString &text);
    void onSavePaperDraft();
    void onPaperTick();
    void onWebAsk();

private:
    void reloadBankList();
    void beginOrResumeSession(int bankId);
    void reloadQuestionList();
    void showQuestionAt(int index);
    void clearAnswerArea();
    void updateStatusBar();
    void updateSelfAssessmentUi(const Question &q);
    void updatePaperUi();
    void refreshPaperTimer();
    void persistCurrentPaperDraft();
    void submitPaper(bool timeUp);
    bool isPaperMode() const { return !m_paperQuestionIds.isEmpty(); }
    bool isAnswerProvided(const Question &q, const AnswerValue &a) const;
    void updateWebAskAction();
    QString formatCorrectAnswer(const Question &q) const;
    void showResult(const PracticeSummary &summary, const QString &note = QString());
    QString gradeFeedbackText(const Question &q, const GradeResult &g) const;

    PluginManager &m_plugins;
    QuestionDao &m_dao;

    QComboBox *m_bankCombo = nullptr;
    QComboBox *m_typeCombo = nullptr;
    QLineEdit *m_searchEdit = nullptr;
    QListWidget *m_questionList = nullptr;
    QLabel *m_stemLabel = nullptr;
    QLabel *m_typeBadge = nullptr;
    QLabel *m_feedbackLabel = nullptr;
    QLabel *m_examLabel = nullptr;
    QLabel *m_selfLabel = nullptr;
    QComboBox *m_selfCombo = nullptr;
    QTextEdit *m_referenceEdit = nullptr;
    QWidget *m_answerContainer = nullptr;
    QVBoxLayout *m_answerLayout = nullptr;
    QPushButton *m_prevButton = nullptr;
    QPushButton *m_nextButton = nullptr;
    QPushButton *m_submitButton = nullptr;
    QPushButton *m_saveDraftButton = nullptr;
    QPushButton *m_finishButton = nullptr;
    QAction *m_wrongOnlyAction = nullptr;
    QAction *m_webAskAction = nullptr;
    QAction *m_exitPaperAction = nullptr;
    QTimer *m_paperTimer = nullptr;
    QTimer *m_autosaveTimer = nullptr;

    QList<Question> m_questions;
    QList<int> m_paperQuestionIds;       // 组卷模式题号顺序；空表示普通题库模式
    QString m_paperTitle;
    QMap<int, AnswerValue> m_savedAnswers;
    QMap<int, GradeResult> m_savedGrades;
    QMap<int, int> m_selfAssessments;   // questionId -> 0/1/2
    QMap<int, int> m_wrongCounts;       // questionId -> 错题次数
    int m_currentIndex = -1;
    int m_sessionId = 0;
    int m_paperTimeLimitSeconds = 0;
    QDateTime m_paperDeadline;
    AnswerEditor *m_editor = nullptr;
    bool m_sessionFinished = false;
    bool m_wrongOnly = false;
    bool m_loadingQuestion = false;
};

} // namespace qe
