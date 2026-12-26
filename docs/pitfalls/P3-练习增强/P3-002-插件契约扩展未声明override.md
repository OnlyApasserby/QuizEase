# P3-002 扩展插件纯虚接口后未在插件头声明 override

- 模块：`src/plugins/extractor/question_extractor/question_extractor.h`
- 分层：`build`
- 严重度：`minor`

## 问题

在 `IQuestionExtractor` 新增纯虚方法 `extractAnswers()` / `mergeAnswers()` 后，`question_extractor.cpp` 已实现，但插件头 `QuestionExtractorPlugin` 未声明这两个成员，MSBuild 报：
- `QuestionExtractorPlugin: 无法实例化抽象类`
- `extractAnswers/mergeAnswers: 成员函数没有在 QuestionExtractorPlugin 中声明`

## 原因

接口头文件新增纯虚函数后，插件声明头未同步添加 `override` 声明；moc 生成代码实例化 `QuestionExtractorPlugin` 时发现仍为抽象类。

## 解决方案

在 `QuestionExtractorPlugin` 声明中补充：
`QList<AnswerEntry> extractAnswers(...) const override;`
`QList<QuestionCandidate> mergeAnswers(...) const override;`

## 预防措施

修改 `src/api/` 下任何纯虚契约后，立即同步所有实现类头文件的 `override` 声明并全量构建（含插件目标），再跑 CTest/e2e。
