#pragma once
// ============================================================================
//  PaperTemplates —— 组卷模板（EX1）
//  提供内置组卷模板：按题型配置抽题数量，供抽题组卷对话框初始化。
// ============================================================================
#include "api/qe_types.h"

#include <QList>
#include <QString>

namespace qe {

struct PaperTemplateItem {
    QuestionType type = QuestionType::Single;
    int count = 0;
};

struct PaperTemplate {
    QString id;
    QString name;
    QString description;
    QList<PaperTemplateItem> items;
};

QList<PaperTemplate> builtinPaperTemplates();

} // namespace qe
