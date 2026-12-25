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
#include <QList>
#include <QMap>
#include <QString>

class QComboBox;
class QLabel;
class QListWidget;
class QPushButton;
class QScrollArea;
class QStackedWidget;
class QTextEdit;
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
    void onConfigureToken();
    void onFinishSession();
    void onAboutPlugins();

private:
    void reloadBankList();
    void reloadQuestionList();
    void showQuestionAt(int index);
    void clearAnswerArea();
    void updateStatusBar();
    void showResult(const PracticeSummary &summary);
    QString gradeFeedbackText(const Question &q, const GradeResult &g) const;

    PluginManager &m_plugins;
    QuestionDao &m_dao;

    QComboBox *m_bankCombo = nullptr;
    QComboBox *m_typeCombo = nullptr;
    QListWidget *m_questionList = nullptr;
    QLabel *m_stemLabel = nullptr;
    QLabel *m_typeBadge = nullptr;
    QLabel *m_feedbackLabel = nullptr;
    QTextEdit *m_referenceEdit = nullptr;
    QWidget *m_answerContainer = nullptr;
    QVBoxLayout *m_answerLayout = nullptr;
    QPushButton *m_prevButton = nullptr;
    QPushButton *m_nextButton = nullptr;
    QPushButton *m_submitButton = nullptr;

    QList<Question> m_questions;
    QMap<int, AnswerValue> m_savedAnswers;
    QMap<int, GradeResult> m_savedGrades;
    int m_currentIndex = -1;
    int m_sessionId = 0;
    AnswerEditor *m_editor = nullptr;
    bool m_sessionFinished = false;
};

} // namespace qe
