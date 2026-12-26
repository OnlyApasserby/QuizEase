#include "host/ImportDialog.h"

#include <QComboBox>
#include <QFileDialog>
#include <QFileInfo>
#include <QHeaderView>
#include <QHBoxLayout>
#include <QLabel>
#include <QMessageBox>
#include <QProgressBar>
#include <QPushButton>
#include <QRegularExpression>
#include <QTableWidget>
#include <QTableWidgetItem>
#include <QTextEdit>
#include <QVBoxLayout>

#include <algorithm>

namespace qe {

namespace {
const QStringList kColumns = {
    QStringLiteral("题型"), QStringLiteral("题干"), QStringLiteral("选项（每行一个）"),
    QStringLiteral("客观题答案"), QStringLiteral("参考答案/解析"), QStringLiteral("分值")
};
const QList<QuestionType> kTypes = {
    QuestionType::Single, QuestionType::Multiple, QuestionType::Judge,
    QuestionType::FillBlank, QuestionType::ShortAnswer, QuestionType::Proof
};
} // namespace

ImportDialog::ImportDialog(IDocumentParser *parser, IQuestionExtractor *extractor,
                           QuestionDao &dao, QWidget *parent)
    : QDialog(parent), m_parser(parser), m_extractor(extractor), m_dao(dao)
{
    setWindowTitle(QStringLiteral("导入文档（MinerU）"));
    resize(1100, 720);

    auto *layout = new QVBoxLayout(this);

    // 文件选择行
    auto *fileRow = new QHBoxLayout;
    m_chooseButton = new QPushButton(QStringLiteral("选择文档…"), this);
    m_fileLabel = new QLabel(QStringLiteral("未选择文件"), this);
    m_fileLabel->setWordWrap(true);
    fileRow->addWidget(m_chooseButton);
    fileRow->addWidget(m_fileLabel, 1);
    layout->addLayout(fileRow);

    // 答案文档行（评分标准 / 答案表，按分节+题号合并）
    auto *answerRow = new QHBoxLayout;
    m_answerButton = new QPushButton(QStringLiteral("选择答案文档并合并…"), this);
    answerRow->addWidget(m_answerButton);
    auto *answerHint = new QLabel(
        QStringLiteral("可选：先解析试卷，再选择评分标准/答案文档（HTML 答案表 + 编号参考答案），按分节与题号自动合并"), this);
    answerHint->setWordWrap(true);
    answerRow->addWidget(answerHint, 1);
    layout->addLayout(answerRow);

    // 解析控制行
    auto *ctrlRow = new QHBoxLayout;
    m_parseButton = new QPushButton(QStringLiteral("开始解析并抽取题目"), this);
    m_cancelButton = new QPushButton(QStringLiteral("取消解析"), this);
    ctrlRow->addWidget(new QLabel(QStringLiteral("导入到题库"), this));
    m_bankCombo = new QComboBox(this);
    for (const BankInfo &b : m_dao.banks())
        m_bankCombo->addItem(b.name, b.id);
    ctrlRow->addWidget(m_bankCombo);
    ctrlRow->addStretch(1);
    ctrlRow->addWidget(m_parseButton);
    ctrlRow->addWidget(m_cancelButton);
    layout->addLayout(ctrlRow);

    m_progress = new QProgressBar(this);
    m_progress->setRange(0, 100);
    m_stageLabel = new QLabel(QStringLiteral("准备就绪"), this);
    layout->addWidget(m_progress);
    layout->addWidget(m_stageLabel);

    m_table = new QTableWidget(0, kColumns.size(), this);
    m_table->setHorizontalHeaderLabels(kColumns);
    m_table->horizontalHeader()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
    m_table->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);
    m_table->horizontalHeader()->setSectionResizeMode(2, QHeaderView::Stretch);
    m_table->horizontalHeader()->setSectionResizeMode(3, QHeaderView::ResizeToContents);
    m_table->horizontalHeader()->setSectionResizeMode(4, QHeaderView::Stretch);
    m_table->horizontalHeader()->setSectionResizeMode(5, QHeaderView::ResizeToContents);
    layout->addWidget(m_table, 1);

    auto *bottomRow = new QHBoxLayout;
    m_deleteButton = new QPushButton(QStringLiteral("删除选中行"), this);
    m_importButton = new QPushButton(QStringLiteral("确认校对并入库"), this);
    auto *closeButton = new QPushButton(QStringLiteral("关闭"), this);
    bottomRow->addWidget(m_deleteButton);
    bottomRow->addStretch(1);
    bottomRow->addWidget(m_importButton);
    bottomRow->addWidget(closeButton);
    layout->addLayout(bottomRow);

    m_log = new QTextEdit(this);
    m_log->setReadOnly(true);
    m_log->setMaximumHeight(110);
    m_log->setPlaceholderText(QStringLiteral("解析日志与告警"));
    layout->addWidget(m_log);

    connect(m_chooseButton, &QPushButton::clicked, this, &ImportDialog::onChooseFile);
    connect(m_parseButton, &QPushButton::clicked, this, &ImportDialog::onParse);
    connect(m_answerButton, &QPushButton::clicked, this, &ImportDialog::onMergeAnswers);
    connect(m_cancelButton, &QPushButton::clicked, this, &ImportDialog::onCancelParse);
    connect(m_deleteButton, &QPushButton::clicked, this, &ImportDialog::onDeleteRow);
    connect(m_importButton, &QPushButton::clicked, this, &ImportDialog::onConfirmImport);
    connect(closeButton, &QPushButton::clicked, this, &QDialog::accept);
    connect(m_table, &QTableWidget::cellChanged, this, [this](int row, int col) {
        if (col == 0 && row >= 0 && row < m_table->rowCount()) {
            // 题型变化时把分值列默认值联动（主观题 0.0，客观题 1.0）
            auto *combo = qobject_cast<QComboBox *>(m_table->cellWidget(row, 0));
            if (!combo) return;
            const QuestionType t = kTypes.value(combo->currentIndex(), QuestionType::Single);
            if (auto *score = m_table->item(row, 5))
                score->setText(isObjective(t) ? QStringLiteral("1.0") : QStringLiteral("0.0"));
        }
    });

    if (!m_parser) {
        m_parseButton->setEnabled(false);
        m_log->append(QStringLiteral("未加载文档解析插件（parser.mineru）。"));
    }
    setBusy(false);
}

ImportDialog::~ImportDialog() = default;

void ImportDialog::setBusy(bool busy)
{
    m_busy = busy;
    m_chooseButton->setEnabled(!busy);
    m_parseButton->setEnabled(!busy && m_parser != nullptr && !m_filePath.isEmpty());
    m_cancelButton->setEnabled(busy);
    if (m_answerButton)
        m_answerButton->setEnabled(!busy && m_parser != nullptr && m_extractor != nullptr
                                   && !m_candidates.isEmpty());
    m_importButton->setEnabled(!busy && m_table->rowCount() > 0);
    m_deleteButton->setEnabled(!busy && m_table->rowCount() > 0);
}

void ImportDialog::onChooseFile()
{
    QStringList filters;
    if (m_parser) {
        QStringList exts;
        for (const QString &ext : m_parser->supportedExtensions())
            exts << QStringLiteral("*.%1").arg(ext);
        filters << QStringLiteral("支持文档 (%1)").arg(exts.join(QLatin1Char(' ')));
    }
    filters << QStringLiteral("所有文件 (*.*)");
    const QString path = QFileDialog::getOpenFileName(this, QStringLiteral("选择文档"),
                                                       QString(), filters.join(QLatin1String(";;")));
    if (path.isEmpty()) return;
    m_filePath = path;
    m_fileLabel->setText(path);
    m_parseButton->setEnabled(!m_busy && m_parser != nullptr);
    m_log->append(QStringLiteral("已选择：%1").arg(path));
}

void ImportDialog::onParse()
{
    if (!m_parser || m_filePath.isEmpty()) return;
    m_table->setRowCount(0);
    m_candidates.clear();
    m_markdown.clear();
    m_log->clear();
    m_parseMode = ParseMode::Questions;

    if (!m_parser->canParse(m_filePath)) {
        m_log->append(QStringLiteral("不支持的文件格式或文件不存在。"));
        return;
    }
    setBusy(true);
    m_stageLabel->setText(QStringLiteral("开始解析…"));
    m_progress->setValue(0);

    connect(m_parser, &IDocumentParser::progressChanged, this, &ImportDialog::onParserProgress,
            Qt::UniqueConnection);
    connect(m_parser, &IDocumentParser::parsed, this, &ImportDialog::onParserFinished,
            Qt::UniqueConnection);
    connect(m_parser, &IDocumentParser::failed, this, &ImportDialog::onParserFailed,
            Qt::UniqueConnection);
    connect(m_parser, &IDocumentParser::canceled, this, [this]() {
        m_parseMode = ParseMode::Questions;
        setBusy(false);
        m_stageLabel->setText(QStringLiteral("已取消解析"));
        m_log->append(QStringLiteral("解析已取消。"));
    }, Qt::UniqueConnection);

    m_parser->parse(m_filePath);
}

void ImportDialog::onMergeAnswers()
{
    if (!m_parser || !m_extractor || m_candidates.isEmpty())
        return;
    QStringList exts;
    for (const QString &ext : m_parser->supportedExtensions())
        exts << QStringLiteral("*.%1").arg(ext);
    const QString filter = QStringLiteral("答案文档 (%1);;所有文件 (*.*)").arg(exts.join(QLatin1Char(' ')));
    const QString path = QFileDialog::getOpenFileName(this, QStringLiteral("选择答案文档（评分标准）"),
                                                       QString(), filter);
    if (path.isEmpty())
        return;
    if (!m_parser->canParse(path)) {
        m_log->append(QStringLiteral("不支持的答案文档格式或文件不存在：%1").arg(path));
        return;
    }

    m_parseMode = ParseMode::Answers;
    setBusy(true);
    m_stageLabel->setText(QStringLiteral("开始解析答案文档…"));
    m_progress->setValue(0);
    m_log->append(QStringLiteral("解析答案文档：%1").arg(QFileInfo(path).fileName()));

    connect(m_parser, &IDocumentParser::progressChanged, this, &ImportDialog::onParserProgress,
            Qt::UniqueConnection);
    connect(m_parser, &IDocumentParser::parsed, this, &ImportDialog::onParserFinished,
            Qt::UniqueConnection);
    connect(m_parser, &IDocumentParser::failed, this, &ImportDialog::onParserFailed,
            Qt::UniqueConnection);
    connect(m_parser, &IDocumentParser::canceled, this, [this]() {
        m_parseMode = ParseMode::Questions;
        setBusy(false);
        m_stageLabel->setText(QStringLiteral("已取消解析"));
        m_log->append(QStringLiteral("答案文档解析已取消。"));
    }, Qt::UniqueConnection);

    m_parser->parse(path);
}

void ImportDialog::onCancelParse()
{
    if (m_parser)
        m_parser->cancel();
}

void ImportDialog::onParserProgress(int percent, const QString &stage)
{
    m_progress->setValue(percent);
    m_stageLabel->setText(stage);
}

void ImportDialog::onParserFinished(const qe::ParseResult &result)
{
    const ParseMode mode = m_parseMode;
    m_parseMode = ParseMode::Questions;

    if (mode == ParseMode::Answers) {
        if (!m_extractor) {
            setBusy(false);
            m_log->append(QStringLiteral("未加载题目抽取插件（extractor.rule），无法合并答案。"));
            return;
        }
        for (const QString &w : result.warnings)
            m_log->append(QStringLiteral("答案文档告警：%1").arg(w));
        QStringList warnings;
        const QList<AnswerEntry> answers = m_extractor->extractAnswers(result.markdown, &warnings);
        m_log->append(QStringLiteral("答案文档解析完成：%1 页，识别 %2 条答案。")
                          .arg(result.pageCount).arg(answers.size()));
        m_candidates = m_extractor->mergeAnswers(m_candidates, answers, &warnings);
        for (const QString &w : warnings)
            m_log->append(QStringLiteral("答案合并告警：%1").arg(w));
        populateTable(m_candidates);
        setBusy(false);
        m_stageLabel->setText(QStringLiteral("答案已合并：共 %1 道候选题，请校对后入库")
                                  .arg(m_candidates.size()));
        return;
    }

    m_markdown = result.markdown;
    m_pageCount = result.pageCount;
    for (const QString &w : result.warnings)
        m_log->append(QStringLiteral("解析告警：%1").arg(w));
    m_log->append(QStringLiteral("解析完成：%1 页，Markdown %2 字符。")
                      .arg(result.pageCount).arg(result.markdown.size()));

    if (!m_extractor) {
        setBusy(false);
        m_log->append(QStringLiteral("未加载题目抽取插件（extractor.rule），仅完成文档解析。"));
        return;
    }
    QStringList warnings;
    m_candidates = m_extractor->extract(result.markdown, &warnings);
    for (const QString &w : warnings)
        m_log->append(QStringLiteral("抽取告警：%1").arg(w));
    populateTable(m_candidates);
    setBusy(false);
    m_stageLabel->setText(QStringLiteral("抽取到 %1 道候选题，请校对后入库").arg(m_candidates.size()));
}

void ImportDialog::onParserFailed(const QString &message)
{
    m_parseMode = ParseMode::Questions;
    setBusy(false);
    m_stageLabel->setText(QStringLiteral("解析失败"));
    m_log->append(QStringLiteral("错误：%1").arg(message));
    QMessageBox::warning(this, QStringLiteral("解析失败"), message);
}

void ImportDialog::updateTableHeader()
{
    m_table->setHorizontalHeaderLabels(kColumns);
}

void ImportDialog::populateTable(const QList<QuestionCandidate> &candidates)
{
    m_table->setRowCount(candidates.size());
    for (int row = 0; row < candidates.size(); ++row) {
        const QuestionCandidate &c = candidates.at(row);
        auto *typeCombo = new QComboBox(m_table);
        for (QuestionType t : kTypes)
            typeCombo->addItem(questionTypeDisplayName(t), static_cast<int>(t));
        typeCombo->setCurrentIndex(kTypes.indexOf(c.type));
        m_table->setCellWidget(row, 0, typeCombo);
        m_table->setItem(row, 1, new QTableWidgetItem(c.stem));
        m_table->setItem(row, 2, new QTableWidgetItem(c.options.join(QLatin1Char('\n'))));
        QString answer;
        if (c.type == QuestionType::FillBlank)
            answer = c.blankAnswers.join(QLatin1Char(';'));
        else if (c.type == QuestionType::Judge) {
            if (c.correctOptions.contains(0))
                answer = QStringLiteral("正确");
            else if (c.correctOptions.contains(1))
                answer = QStringLiteral("错误");
        } else if (isObjective(c.type)) {
            QStringList letters;
            for (int idx : c.correctOptions)
                letters.append(QChar(QLatin1Char('A').unicode() + idx));
            answer = letters.join(QLatin1Char(','));
        }
        m_table->setItem(row, 3, new QTableWidgetItem(answer));
        QString ref = c.referenceAnswer;
        if (!c.analysis.isEmpty())
            ref += (ref.isEmpty() ? QString() : QStringLiteral("\n\n")) + QStringLiteral("解析：") + c.analysis;
        m_table->setItem(row, 4, new QTableWidgetItem(ref));
        m_table->setItem(row, 5, new QTableWidgetItem(QString::number(c.score, 'g', 2)));
    }
    updateTableHeader();
}

Question ImportDialog::candidateToQuestion(int row) const
{
    Question q;
    q.bankId = m_bankCombo->currentData().toInt();
    auto *combo = qobject_cast<QComboBox *>(m_table->cellWidget(row, 0));
    q.type = combo ? static_cast<QuestionType>(combo->currentData().toInt()) : QuestionType::Single;
    q.stem = m_table->item(row, 1) ? m_table->item(row, 1)->text().trimmed() : QString();
    q.options = m_table->item(row, 2)
                    ? m_table->item(row, 2)->text().split(QLatin1Char('\n'), Qt::SkipEmptyParts)
                    : QStringList();
    for (QString &opt : q.options) opt = opt.trimmed();
    const QString answer = m_table->item(row, 3) ? m_table->item(row, 3)->text().trimmed() : QString();
    const QString ref = m_table->item(row, 4) ? m_table->item(row, 4)->text().trimmed() : QString();
    q.score = m_table->item(row, 5) ? m_table->item(row, 5)->text().toDouble() : 1.0;
    q.sourceRef = m_filePath.isEmpty() ? QStringLiteral("import")
                                       : QStringLiteral("%1").arg(m_filePath.section(QLatin1Char('/'), -1));

    if (q.type == QuestionType::Judge) {
        if (q.options.size() < 2)
            q.options = QStringList{ QStringLiteral("正确"), QStringLiteral("错误") };
        const QString s = answer.trimmed();
        int idx = -1;
        if (s == QStringLiteral("正确") || s == QStringLiteral("对") || s.compare(QLatin1String("T"), Qt::CaseInsensitive) == 0
            || s.compare(QLatin1String("A"), Qt::CaseInsensitive) == 0)
            idx = 0;
        else if (s == QStringLiteral("错误") || s == QStringLiteral("错") || s.compare(QLatin1String("F"), Qt::CaseInsensitive) == 0
                 || s.compare(QLatin1String("B"), Qt::CaseInsensitive) == 0)
            idx = 1;
        if (idx >= 0)
            q.correctOptions = { idx };
        q.referenceAnswer = ref;
    } else if (q.type == QuestionType::FillBlank) {
        q.blankAnswers = answer.split(QLatin1Char(';'), Qt::SkipEmptyParts);
        q.referenceAnswer = ref;
    } else if (isObjective(q.type)) {
        const QStringList parts = answer.split(QRegularExpression(QStringLiteral("[,，、\\s]+")),
                                               Qt::SkipEmptyParts);
        for (const QString &p : parts) {
            const QString s = p.trimmed().toUpper();
            if (s.size() == 1 && s.at(0) >= QLatin1Char('A') && s.at(0) <= QLatin1Char('H')) {
                int idx = s.at(0).unicode() - QLatin1Char('A').unicode();
                if (idx < q.options.size() && !q.correctOptions.contains(idx))
                    q.correctOptions.append(idx);
            }
        }
        std::sort(q.correctOptions.begin(), q.correctOptions.end());
        q.referenceAnswer = ref;
    } else {
        q.referenceAnswer = ref;
        q.score = 0.0;
    }
    return q;
}

void ImportDialog::onDeleteRow()
{
    const int row = m_table->currentRow();
    if (row >= 0)
        m_table->removeRow(row);
}

void ImportDialog::onConfirmImport()
{
    if (m_table->rowCount() == 0) return;
    QList<Question> questions;
    for (int row = 0; row < m_table->rowCount(); ++row) {
        Question q = candidateToQuestion(row);
        if (q.stem.isEmpty()) continue;
        if (q.type == QuestionType::Judge && q.options.size() < 2)
            q.options = QStringList{ QStringLiteral("正确"), QStringLiteral("错误") };
        questions.append(q);
    }
    if (questions.isEmpty()) {
        QMessageBox::warning(this, QStringLiteral("无有效题目"), QStringLiteral("没有可入库的有效题目。"));
        return;
    }
    QString err;
    if (!m_dao.insertQuestions(questions, &err)) {
        QMessageBox::critical(this, QStringLiteral("入库失败"), err);
        return;
    }
    m_dao.recordImport(m_filePath,
                       QFileInfo(m_filePath).suffix().toLower(),
                       m_pageCount, questions.size(), QStringLiteral("ok"), QString());
    QMessageBox::information(this, QStringLiteral("导入成功"),
                             QStringLiteral("已入库 %1 道题目。").arg(questions.size()));
    accept();
}

} // namespace qe
