# P2-001 QLatin1String 包裹中文导致比较恒为假

- 模块：`src/plugins/extractor/question_extractor/question_extractor.cpp`
- 分层：`test`
- 严重度：`major`

## 问题

规则切题时 `label == QLatin1String("解析")` 恒为 false，导致「解析：xxx」行被当作答案而非解析；`tst_extractor::extractsSixTypes` 中第 1 题被误判为多选、答案解析错位。

## 原因

`QLatin1String` 把字面量字节按 Latin-1 解释，源码中的中文 UTF-8 字节被拆成多个 latin1 字符，与 `QString` 中正确解码的「解析」永不相等。`QStringLiteral` 才是 Unicode 字符串的正确字面量。

## 解决方案

把所有含非 ASCII 字符的 `QLatin1String("...")` 统一替换为 `QStringLiteral("...")`。纯 ASCII 字面量（如 `"true"`、`"a"`）可保留 `QLatin1String`。

## 预防措施

Qt6 中含中文/全角符号的字面量一律用 `QStringLiteral`；代码审查时用正则 `QLatin1String\("[^"]*[^\x00-\x7F]` 扫描，命中即改。
