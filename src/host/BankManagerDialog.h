#pragma once
// ============================================================================
//  BankManagerDialog —— 题库管理（EX1）
//  提供题库搜索、新增、修改、删除；删除题库会级联删除其中题目。
// ============================================================================
#include "core/QuestionDao.h"

#include <QDialog>

class QLabel;
class QLineEdit;
class QTableWidget;

namespace qe {

class BankManagerDialog : public QDialog
{
    Q_OBJECT
public:
    explicit BankManagerDialog(QuestionDao &dao, QWidget *parent = nullptr);

private slots:
    void reloadTable();
    void onAddBank();
    void onEditBank();
    void onDeleteBank();

private:
    int selectedBankId() const;
    void selectBank(int bankId);
    bool promptBank(const QString &title, QString &name, QString &description);

    QuestionDao &m_dao;
    QLineEdit *m_searchEdit = nullptr;
    QLabel *m_countLabel = nullptr;
    QTableWidget *m_table = nullptr;
};

} // namespace qe
