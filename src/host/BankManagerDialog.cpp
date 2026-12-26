#include "host/BankManagerDialog.h"

#include <QDialogButtonBox>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QTableWidget>
#include <QTableWidgetItem>
#include <QTextEdit>
#include <QVBoxLayout>

namespace qe {

BankManagerDialog::BankManagerDialog(QuestionDao &dao, QWidget *parent)
    : QDialog(parent), m_dao(dao)
{
    setWindowTitle(QStringLiteral("题库管理"));
    resize(760, 460);

    auto *layout = new QVBoxLayout(this);

    auto *topRow = new QHBoxLayout;
    topRow->addWidget(new QLabel(QStringLiteral("搜索题库"), this));
    m_searchEdit = new QLineEdit(this);
    m_searchEdit->setPlaceholderText(QStringLiteral("按题库名称或描述搜索…"));
    topRow->addWidget(m_searchEdit, 1);
    auto *addButton = new QPushButton(QStringLiteral("新增题库"), this);
    auto *editButton = new QPushButton(QStringLiteral("修改选中"), this);
    auto *deleteButton = new QPushButton(QStringLiteral("删除选中"), this);
    topRow->addWidget(addButton);
    topRow->addWidget(editButton);
    topRow->addWidget(deleteButton);
    layout->addLayout(topRow);

    m_table = new QTableWidget(0, 4, this);
    m_table->setHorizontalHeaderLabels({
        QStringLiteral("题库名称"), QStringLiteral("描述"),
        QStringLiteral("题目数"), QStringLiteral("ID")
    });
    m_table->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_table->setSelectionMode(QAbstractItemView::SingleSelection);
    m_table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_table->horizontalHeader()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
    m_table->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);
    m_table->horizontalHeader()->setSectionResizeMode(2, QHeaderView::ResizeToContents);
    m_table->horizontalHeader()->setSectionResizeMode(3, QHeaderView::ResizeToContents);
    layout->addWidget(m_table, 1);

    auto *bottomRow = new QHBoxLayout;
    m_countLabel = new QLabel(this);
    bottomRow->addWidget(m_countLabel);
    bottomRow->addStretch(1);
    auto *closeButton = new QPushButton(QStringLiteral("关闭"), this);
    bottomRow->addWidget(closeButton);
    layout->addLayout(bottomRow);

    connect(m_searchEdit, &QLineEdit::textChanged, this, &BankManagerDialog::reloadTable);
    connect(addButton, &QPushButton::clicked, this, &BankManagerDialog::onAddBank);
    connect(editButton, &QPushButton::clicked, this, &BankManagerDialog::onEditBank);
    connect(deleteButton, &QPushButton::clicked, this, &BankManagerDialog::onDeleteBank);
    connect(closeButton, &QPushButton::clicked, this, &QDialog::accept);
    connect(m_table, &QTableWidget::cellDoubleClicked, this, [this](int, int) { onEditBank(); });

    reloadTable();
}

void BankManagerDialog::reloadTable()
{
    const QList<BankInfo> banks = m_dao.searchBanks(m_searchEdit ? m_searchEdit->text() : QString());
    m_table->setRowCount(banks.size());
    for (int row = 0; row < banks.size(); ++row) {
        const BankInfo &b = banks.at(row);
        auto *nameItem = new QTableWidgetItem(b.name);
        nameItem->setData(Qt::UserRole, b.id);
        m_table->setItem(row, 0, nameItem);
        m_table->setItem(row, 1, new QTableWidgetItem(b.description));
        m_table->setItem(row, 2, new QTableWidgetItem(QString::number(b.questionCount)));
        m_table->setItem(row, 3, new QTableWidgetItem(QString::number(b.id)));
    }
    m_countLabel->setText(QStringLiteral("共 %1 个题库（删除题库会同时删除其中题目，且不可恢复）")
                              .arg(banks.size()));
    if (!banks.isEmpty() && m_table->currentRow() < 0)
        m_table->setCurrentCell(0, 0);
}

int BankManagerDialog::selectedBankId() const
{
    const int row = m_table->currentRow();
    if (row < 0 || row >= m_table->rowCount())
        return 0;
    const QTableWidgetItem *item = m_table->item(row, 0);
    return item ? item->data(Qt::UserRole).toInt() : 0;
}

void BankManagerDialog::selectBank(int bankId)
{
    for (int row = 0; row < m_table->rowCount(); ++row) {
        const QTableWidgetItem *item = m_table->item(row, 0);
        if (item && item->data(Qt::UserRole).toInt() == bankId) {
            m_table->setCurrentCell(row, 0);
            return;
        }
    }
}

bool BankManagerDialog::promptBank(const QString &title, QString &name, QString &description)
{
    QDialog dlg(this);
    dlg.setWindowTitle(title);
    auto *layout = new QVBoxLayout(&dlg);
    auto *form = new QFormLayout;
    auto *nameEdit = new QLineEdit(name, &dlg);
    nameEdit->setPlaceholderText(QStringLiteral("题库名称（必填且唯一）"));
    auto *descEdit = new QTextEdit(&dlg);
    descEdit->setMaximumHeight(90);
    descEdit->setPlainText(description);
    form->addRow(QStringLiteral("名称"), nameEdit);
    form->addRow(QStringLiteral("描述"), descEdit);
    layout->addLayout(form);
    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dlg);
    layout->addWidget(buttons);
    connect(buttons, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);

    while (dlg.exec() == QDialog::Accepted) {
        const QString candidate = nameEdit->text().trimmed();
        if (candidate.isEmpty()) {
            QMessageBox::warning(this, title, QStringLiteral("题库名称不能为空。"));
            continue;
        }
        name = candidate;
        description = descEdit->toPlainText().trimmed();
        return true;
    }
    return false;
}

void BankManagerDialog::onAddBank()
{
    QString name, desc;
    if (!promptBank(QStringLiteral("新增题库"), name, desc))
        return;
    QString err;
    const int id = m_dao.addBank(name, desc, &err);
    if (id <= 0) {
        QMessageBox::warning(this, QStringLiteral("新增题库失败"), err);
        return;
    }
    reloadTable();
    selectBank(id);
}

void BankManagerDialog::onEditBank()
{
    const int id = selectedBankId();
    if (id <= 0) {
        QMessageBox::information(this, QStringLiteral("修改题库"), QStringLiteral("请先选中一个题库。"));
        return;
    }
    const int row = m_table->currentRow();
    QString name = m_table->item(row, 0) ? m_table->item(row, 0)->text() : QString();
    QString desc = m_table->item(row, 1) ? m_table->item(row, 1)->text() : QString();
    if (!promptBank(QStringLiteral("修改题库"), name, desc))
        return;
    QString err;
    if (!m_dao.updateBank(id, name, desc, &err)) {
        QMessageBox::warning(this, QStringLiteral("修改题库失败"), err);
        return;
    }
    reloadTable();
    selectBank(id);
}

void BankManagerDialog::onDeleteBank()
{
    const int id = selectedBankId();
    if (id <= 0) {
        QMessageBox::information(this, QStringLiteral("删除题库"), QStringLiteral("请先选中一个题库。"));
        return;
    }
    const int row = m_table->currentRow();
    const QString name = m_table->item(row, 0) ? m_table->item(row, 0)->text() : QString();
    const int count = m_dao.questionCountInBank(id);
    if (QMessageBox::question(
            this, QStringLiteral("删除题库"),
            QStringLiteral("确定删除题库「%1」吗？\n将同时删除其中 %2 道题目及关联作答记录，且不可恢复。")
                .arg(name).arg(count))
        != QMessageBox::Yes) {
        return;
    }
    QString err;
    if (!m_dao.deleteBank(id, &err)) {
        QMessageBox::warning(this, QStringLiteral("删除题库失败"), err);
        return;
    }
    reloadTable();
}

} // namespace qe
