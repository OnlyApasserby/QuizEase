#pragma once
// ============================================================================
//  ImportDialog —— 文档导入向导（P2）
//  流程：选文件 -> MinerU 解析 -> 规则切题 -> 表格预览校对（可编辑）-> 批量入库
//  仅通过 IDocumentParser / IQuestionExtractor / QuestionDao 契约协作。
// ============================================================================
#include "api/idocumentparser.h"
#include "api/iextractor.h"
#include "api/qe_types.h"
#include "core/QuestionDao.h"

#include <QDialog>
#include <QList>
#include <QString>

class QComboBox;
class QLabel;
class QProgressBar;
class QPushButton;
class QTableWidget;
class QTextEdit;

namespace qe {

class ImportDialog : public QDialog
{
    Q_OBJECT
public:
    explicit ImportDialog(IDocumentParser *parser, IQuestionExtractor *extractor,
                          QuestionDao &dao, QWidget *parent = nullptr);
    ~ImportDialog() override;

private slots:
    void onChooseFile();
    void onParse();
    void onCancelParse();
    void onParserProgress(int percent, const QString &stage);
    void onParserFinished(const qe::ParseResult &result);
    void onParserFailed(const QString &message);
    void onMergeAnswers();
    void onDeleteRow();
    void onConfirmImport();

private:
    enum class ParseMode { Questions, Answers };
    void setBusy(bool busy);
    void populateTable(const QList<QuestionCandidate> &candidates);
    void updateTableHeader();
    Question candidateToQuestion(int row) const;

    IDocumentParser *m_parser = nullptr;
    IQuestionExtractor *m_extractor = nullptr;
    QuestionDao &m_dao;

    QString m_filePath;
    QString m_markdown;
    int m_pageCount = 0;
    bool m_busy = false;
    ParseMode m_parseMode = ParseMode::Questions;
    QList<QuestionCandidate> m_candidates;

    QLabel *m_fileLabel = nullptr;
    QComboBox *m_bankCombo = nullptr;
    QProgressBar *m_progress = nullptr;
    QLabel *m_stageLabel = nullptr;
    QTableWidget *m_table = nullptr;
    QTextEdit *m_log = nullptr;
    QPushButton *m_chooseButton = nullptr;
    QPushButton *m_parseButton = nullptr;
    QPushButton *m_cancelButton = nullptr;
    QPushButton *m_answerButton = nullptr;
    QPushButton *m_importButton = nullptr;
    QPushButton *m_deleteButton = nullptr;
};

} // namespace qe
