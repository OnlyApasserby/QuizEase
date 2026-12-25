# P1-001 空 QString 绑定导致 NOT NULL 约束失败

- 模块：`src/core/QuestionDao.cpp`
- 分层：`test`
- 严重度：`minor`

## 问题

`QuestionDao::insertQuestion` 插入题目时，若 `referenceAnswer` / `analysis` / `stem` / `sourceRef` 为空（`QString()` 默认构造为 null），Qt 的 QSqlQuery 会把它绑定为 SQL `NULL`，触发 `NOT NULL constraint failed: questions.reference_answer`。`tst_database::insertAndDelete` 首次运行失败。

## 原因

Qt 中 `QString()` 是 null 字符串，与空字符串 `""` 不同；QSqlDriver 对 null QString 绑定 SQL NULL。而 schema.sql 中这些列为 `NOT NULL DEFAULT ''`，仅在省略列时取默认值，显式绑定 NULL 会失败。

## 解决方案

在 `insertQuestion` / `updateQuestion` 中对可能为空的文本列统一做 `isEmpty() ? QStringLiteral("") : value` 归一化，再 `addBindValue`。

## 预防措施

所有写入 `NOT NULL` 文本列的地方统一归一化空串；DAO 的插入/更新测试必须覆盖「仅填必填字段」的最小题目对象。
