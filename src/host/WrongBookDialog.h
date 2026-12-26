#pragma once
// ============================================================================
//  WrongBookDialog —— 错题本管理（EX1）
//  支持按分类/关键词筛选错题，为错题设置分类与自定义标签，移除错题。
// ============================================================================
#include "core/QuestionDao.h"

#include <QDialog>

class QComboBox;
class QLabel;
class QLineEdit;
class QTableWidget;

namespace qe {

class WrongBookDialog : public QDialog
{
    Q_OBJECT
public:
    explicit WrongBookDialog(QuestionDao &dao, QWidget *parent = nullptr);

private slots:
    void reloadList();
    void onRemoveSelected();

private:
    QuestionDao &m_dao;
    QLineEdit *m_searchEdit = nullptr;
    QComboBox *m_categoryCombo = nullptr;
    QLabel *m_countLabel = nullptr;
    QTableWidget *m_table = nullptr;
};

} // namespace qe
