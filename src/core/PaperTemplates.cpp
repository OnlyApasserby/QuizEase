#include "core/PaperTemplates.h"

namespace qe {

QList<PaperTemplate> builtinPaperTemplates()
{
    QList<PaperTemplate> templates;

    templates.append(PaperTemplate{
        QStringLiteral("comprehensive"),
        QStringLiteral("综合练习卷"),
        QStringLiteral("覆盖六种题型的常规练习卷：单选 10、多选 3、判断 5、填空 2、简答 2。"),
        {
            { QuestionType::Single, 10 },
            { QuestionType::Multiple, 3 },
            { QuestionType::Judge, 5 },
            { QuestionType::FillBlank, 2 },
            { QuestionType::ShortAnswer, 2 }
        }
    });

    templates.append(PaperTemplate{
        QStringLiteral("objective"),
        QStringLiteral("客观题专项"),
        QStringLiteral("只抽客观题，适合快速自测与计分：单选 15、多选 5、判断 10。"),
        {
            { QuestionType::Single, 15 },
            { QuestionType::Multiple, 5 },
            { QuestionType::Judge, 10 }
        }
    });

    templates.append(PaperTemplate{
        QStringLiteral("basic"),
        QStringLiteral("基础概念巩固"),
        QStringLiteral("少量单选/判断/填空，适合短时复习：单选 8、判断 8、填空 4。"),
        {
            { QuestionType::Single, 8 },
            { QuestionType::Judge, 8 },
            { QuestionType::FillBlank, 4 }
        }
    });

    templates.append(PaperTemplate{
        QStringLiteral("subjective"),
        QStringLiteral("主观题专项"),
        QStringLiteral("只抽主观题练习并对照参考答案自评：简答 3、证明 2。"),
        {
            { QuestionType::ShortAnswer, 3 },
            { QuestionType::Proof, 2 }
        }
    });

    templates.append(PaperTemplate{
        QStringLiteral("full"),
        QStringLiteral("全题型摸底"),
        QStringLiteral("六种题型各抽若干题，用于完整摸底：单选 10、多选 3、判断 5、填空 2、简答 2、证明 1。"),
        {
            { QuestionType::Single, 10 },
            { QuestionType::Multiple, 3 },
            { QuestionType::Judge, 5 },
            { QuestionType::FillBlank, 2 },
            { QuestionType::ShortAnswer, 2 },
            { QuestionType::Proof, 1 }
        }
    });

    return templates;
}

} // namespace qe
