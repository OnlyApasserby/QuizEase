# P2-003 MinerU 紧凑排版粘连与页数统计为 0

- 模块：`src/plugins/extractor/question_extractor/question_extractor.cpp`、`src/plugins/parser/mineru_parser/mineru_parser.cpp`
- 分层：`run`
- 严重度：`major`

## 问题

用 `test_PDF/Test1_试卷.pdf`（12 页 MySQL 试卷）跑实际链路（MinerU 云端解析 → 规则切题）时发现：
1. `ParseResult.pageCount` 恒为 0，即使轮询阶段显示「11/12 页」。
2. MinerU 把紧凑排版的题号/选项挤进同一行，如 `3、下列…。（ )A、空间索引B、全文索引C、非空索引D、唯一索引4、下列…`，导致抽取器把 4 个选项吞进题干、把下一题并进上一题，164 道题中大量被误判为简答题（正确应约 89 道单选）。
3. `cleanLine` 先把 `*` 替换为空格再还原 `\*`，导致 `A、\*` 选项内容丢失；`DELETE、UPDATE` 中的 `E、` 被误判为选项标记而断行。

## 原因

1. MinerU 在 `state=done` 时返回的 `extract_progress.total_pages` 缺失，页数只在轮询阶段给出。
2. 规则切题按 `\n` 分行，未对行内粘连的选项/题号做归一化。
3. 转义还原顺序错误；断行策略未区分「选项字母标记」与「SQL 关键字尾字母 + 顿号」。

## 解决方案

1. `MineruParserPlugin` 新增 `m_totalPages` 成员，轮询时缓存 `total_pages`，`done` 时 `total>0 ? total : m_totalPages`。
2. 抽取器新增 `normalizeLayout()`：先统一 Markdown 硬换行；在 `[A-H][、．]` / 中文后的 `[A-H][.)]` 前断行；用 SQL 关键字白名单临时保护 `DELETE、UPDATE` 等；在选项行尾粘连的 `N、` 题号前断行。
3. `cleanLine` 先还原 `\*` 等反斜杠转义，再去除强调标记，不再全局替换 `*`。

## 预防措施

- 用真实 PDF（`test_PDF/`）作为回归样本，新增 `tests/e2e_mineru.exe`（支持 `.md` 缓存复用，零配额复测）并记录基线指标：修复前 4 选项完整题 22 道，修复后 88 道（详见 `docs/e2e-report.md`）。
- 抽取告警保留「请人工校对」，契合「解析预览 + 人工校对」设计，不追求黑盒全自动。

## 实测结论（2026-12-25）

- 试卷 PDF：MinerU 解析成功（12 页，13,714 字符），抽取 164 道候选题（89 单选 / 75 简答，88 道 4 选项完整）。
- 评分标准 PDF：MinerU 解析成功（4 页，13,491 字符），选择题答案以 HTML `<table>` 形式给出（题号 1–90 对应 A–D），SQL 操作题参考答案为正文段落。
- **未覆盖**：答案表（HTML table）解析与「试卷 + 评分标准」跨文档答案合并，属后续阶段规则完善；因此全部候选题仍带「缺少客观题答案，请人工校对」告警。
