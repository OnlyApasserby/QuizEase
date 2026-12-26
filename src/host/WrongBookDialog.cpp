#include "host/WrongBookDialog.h"

#include <QComboBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QRegularExpression>
#include <QSignalBlocker>
#include <QTableWidget>
#include <QTableWidgetItem>
#include <QVBoxLayout>

namespace qe {

namespace {
const QStringList kPresetCategories = {
    QStringLiteral("未分类"), QStringLiteral("概念不清"), QStringLiteral("计算错误"),
    QStringLiteral("审题不清"), QStringLiteral("粗心失误"), QStringLiteral("技能不熟"),
    QStringLiteral("其他")
};

QStringList parseTags(const QString &text)
{
    QStringList out;
    const QStringList parts = text.split(QRegularExpression(QStringLiteral("[,，;；]+")),
                                         Qt::SkipEmptyParts);
    for (const QString &part : parts) {
        const QString t = part.trimmed();
        if (!t.isEmpty() && !out.contains(t))
            out.append(t);
    }
    return out;
}
} // namespace

WrongBookDialog::WrongBookDialog(QuestionDao &dao, QWidget *parent)
    : QDialog(parent), m_dao(dao)
{
    setWindowTitle(QStringLiteral("错题本管理（分类与标签）"));
    resize(980, 560);

    auto *layout = new QVBoxLayout(this);

    auto *topRow = new QHBoxLayout;
    topRow->addWidget(new QLabel(QStringLiteral("搜索"), this));
    m_searchEdit = new QLineEdit(this);
    m_searchEdit->setPlaceholderText(QStringLiteral("搜索题干、标签或分类…"));
    topRow->addWidget(m_searchEdit, 1);
    topRow->addWidget(new QLabel(QStringLiteral("分类"), this));
    m_categoryCombo = new QComboBox(this);
    m_categoryCombo->setMinimumWidth(140);
    topRow->addWidget(m_categoryCombo);
    auto *removeButton = new QPushButton(QStringLiteral("移除选中错题"), this);
    topRow->addWidget(removeButton);
    layout->addLayout(topRow);

    m_table = new QTableWidget(0, 6, this);
    m_table->setHorizontalHeaderLabels({
        QStringLiteral("题干"), QStringLiteral("题型"), QStringLiteral("错误次数"),
        QStringLiteral("分类"), QStringLiteral("标签（逗号分隔）"), QStringLiteral("最近错误时间")
    });
    m_table->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_table->setSelectionMode(QAbstractItemView::SingleSelection);
    m_table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_table->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    m_table->horizontalHeader()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    m_table->horizontalHeader()->setSectionResizeMode(2, QHeaderView::ResizeToContents);
    m_table->horizontalHeader()->setSectionResizeMode(3, QHeaderView::ResizeToContents);
    m_table->horizontalHeader()->setSectionResizeMode(4, QHeaderView::ResizeToContents);
    m_table->horizontalHeader()->setSectionResizeMode(5, QHeaderView::ResizeToContents);
    layout->addWidget(m_table, 1);

    auto *bottomRow = new QHBoxLayout;
    m_countLabel = new QLabel(this);
    bottomRow->addWidget(m_countLabel);
    bottomRow->addStretch(1);
    auto *closeButton = new QPushButton(QStringLiteral("关闭"), this);
    bottomRow->addWidget(closeButton);
    layout->addLayout(bottomRow);

    connect(m_searchEdit, &QLineEdit::textChanged, this, &WrongBookDialog::reloadList);
    connect(m_categoryCombo, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, &WrongBookDialog::reloadList);
    connect(removeButton, &QPushButton::clicked, this, &WrongBookDialog::onRemoveSelected);
    connect(closeButton, &QPushButton::clicked, this, &QDialog::accept);

    reloadList();
}

void WrongBookDialog::reloadList()
{
    const QList<WrongQuestionInfo> all = m_dao.wrongQuestions();

    // 刷新分类下拉（保留当前筛选）
    const QString currentCategory = m_categoryCombo->currentData().toString();
    QMap<QString, int> categoryCounts;
    for (const WrongQuestionInfo &info : all)
        categoryCounts[info.category] += 1;
    {
        const QSignalBlocker blocker(m_categoryCombo);
        m_categoryCombo->clear();
        m_categoryCombo->addItem(QStringLiteral("全部分类"), QString());
        for (const QString &cat : kPresetCategories)
            if (categoryCounts.contains(cat))
                m_categoryCombo->addItem(QStringLiteral("%1 (%2)").arg(cat).arg(categoryCounts.value(cat)), cat);
        for (auto it = categoryCounts.constBegin(); it != categoryCounts.constEnd(); ++it) {
            if (!kPresetCategories.contains(it.key()) && !it.key().isEmpty())
                m_categoryCombo->addItem(QStringLiteral("%1 (%2)").arg(it.key()).arg(it.value()), it.key());
        }
        const int idx = m_categoryCombo->findData(currentCategory);
        m_categoryCombo->setCurrentIndex(idx >= 0 ? idx : 0);
    }
    const QString categoryFilter = m_categoryCombo->currentData().toString();
    const QString keyword = m_searchEdit->text().trimmed();

    struct Row {
        WrongQuestionInfo info;
        Question question;
    };
    QList<Row> rows;
    for (const WrongQuestionInfo &info : all) {
        if (!categoryFilter.isEmpty() && info.category != categoryFilter)
            continue;
        const Question q = m_dao.questionById(info.questionId);
        if (!q.isValid())
            continue;
        if (!keyword.isEmpty()) {
            const QString haystack = q.stem + QLatin1Char('\n') + info.category + QLatin1Char('\n')
                                     + info.tags.join(QLatin1Char(','));
            if (!haystack.contains(keyword, Qt::CaseInsensitive))
                continue;
        }
        rows.append(Row{ info, q });
    }

    m_table->setRowCount(rows.size());
    for (int row = 0; row < rows.size(); ++row) {
        const WrongQuestionInfo &info = rows.at(row).info;
        const Question &q = rows.at(row).question;

        auto *stemItem = new QTableWidgetItem(q.stem);
        stemItem->setToolTip(q.stem);
        stemItem->setData(Qt::UserRole, info.questionId);
        m_table->setItem(row, 0, stemItem);
        m_table->setItem(row, 1, new QTableWidgetItem(questionTypeDisplayName(q.type)));
        m_table->setItem(row, 2, new QTableWidgetItem(QString::number(info.wrongCount)));
        m_table->setItem(row, 5, new QTableWidgetItem(info.lastWrongAt));

        auto *categoryCombo = new QComboBox(m_table);
        categoryCombo->setEditable(true);
        categoryCombo->addItems(kPresetCategories);
        categoryCombo->setCurrentText(info.category.isEmpty() ? QStringLiteral("未分类") : info.category);
        m_table->setCellWidget(row, 3, categoryCombo);

        auto *tagsEdit = new QLineEdit(m_table);
        tagsEdit->setText(info.tags.join(QStringLiteral("，")));
        tagsEdit->setPlaceholderText(QStringLiteral("多个标签用逗号分隔"));
        m_table->setCellWidget(row, 4, tagsEdit);

        const int qid = info.questionId;
        auto saveMeta = [this, qid, categoryCombo, tagsEdit]() {
            const QString category = categoryCombo->currentText().trimmed().isEmpty()
                                         ? QStringLiteral("未分类")
                                         : categoryCombo->currentText().trimmed();
            const QStringList tags = parseTags(tagsEdit->text());
            if (m_dao.updateWrongQuestionMeta(qid, category, tags))
                m_countLabel->setText(QStringLiteral("已保存：%1（分类：%2，标签：%3）")
                                          .arg(qid).arg(category)
                                          .arg(tags.isEmpty() ? QStringLiteral("无")
                                                              : tags.join(QStringLiteral("、"))));
        };
        connect(categoryCombo, &QComboBox::currentTextChanged, this,
                [saveMeta](const QString &) { saveMeta(); });
        connect(tagsEdit, &QLineEdit::editingFinished, this, saveMeta);
    }

    m_countLabel->setText(QStringLiteral("共 %1 道错题（筛选后显示 %2 道）；修改分类/标签后自动保存")
                              .arg(all.size()).arg(rows.size()));
}

void WrongBookDialog::onRemoveSelected()
{
    const int row = m_table->currentRow();
    if (row < 0 || row >= m_table->rowCount()) {
        QMessageBox::information(this, QStringLiteral("错题本"), QStringLiteral("请先选中一条错题。"));
        return;
    }
    const QTableWidgetItem *item = m_table->item(row, 0);
    const int qid = item ? item->data(Qt::UserRole).toInt() : 0;
    if (qid <= 0)
        return;
    m_dao.removeWrongQuestion(qid);
    reloadList();
}

} // namespace qe
