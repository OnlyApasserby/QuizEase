# Pitfall index

Single entry point for pitfall records (reachable from docs/README.md in one hop).
Entries live in per-phase subfolders: <code>-<name>/<code>-<NNN>-<slug>.md.
Each entry carries four required sections: Problem / Cause / Solution / Prevention.

Confirm the phase map with the user at project start (workspace-manage section 3.1).
Main phases are deliverable MILESTONES of the project: P1, P2, ... (one deliverable
milestone per phase); suggest a milestone list from the project goals, then confirm.
Extended phases EX1, EX2, ... are development stages entered only AFTER all original
goals are delivered and which do NOT change core functionality.

Entry folders stop at the phase level; module, error layer and severity are ENTRY
fields (not subfolders).

## Phase map

用户确认（2026-12-25）：主阶段 = 可交付里程碑 P1–P4。

| Code | Phase (milestone goal) | Type | Status | Dir |
|---|---|---|---|---|
| P1 | 核心练习闭环（插件化骨架 + 6 题型作答控件 + SQLite 题库 + 客观题判分 + 主观题做过标记） | main | 已验收 | ./P1-核心练习闭环/ |
| P2 | MinerU 文档导入（PDF/Word/Excel 解析 + 题目抽取 + 预览校对入库） | main | 已验收 | ./P2-MinerU文档导入/ |
| P3 | 主观题自评、错题本、会话恢复与统计 | main | 未开始 | ./P3-练习增强/ |
| P4 | 题型/解析规则完善、导入导出与打包发布 | main | 未开始 | ./P4-完善与发布/ |

## By phase

### P1 核心练习闭环

- [P1-001](./P1-核心练习闭环/P1-001-空QString绑定NOT NULL列.md) — 空 QString 绑定导致 NOT NULL 约束失败

### P2 MinerU 文档导入

- [P2-001](./P2-MinerU文档导入/P2-001-QLatin1String中文比较失效.md) — QLatin1String 包裹中文导致比较恒为假
- [P2-002](./P2-MinerU文档导入/P2-002-QObject派生接口的插件Q_INTERFACES.md) — QObject 派生接口的插件 Q_INTERFACES 声明
- [P2-003](./P2-MinerU文档导入/P2-003-MinerU紧凑排版与页数统计.md) — MinerU 紧凑排版粘连与页数统计为 0（真实 PDF 实测）

## All entries

| ID | Phase | Module | Layer | Severity | Symptom | Date | Link |
|---|---|---|---|---|---|---|---|
| P1-001 | P1 核心练习闭环 | src/core/QuestionDao.cpp | test | minor | NOT NULL constraint failed | 2026-12-25 | [P1-001](./P1-核心练习闭环/P1-001-空QString绑定NOT NULL列.md) |
| P2-001 | P2 MinerU 文档导入 | src/plugins/extractor/question_extractor | test | major | 中文标签比较失效导致答案错位 | 2026-12-25 | [P2-001](./P2-MinerU文档导入/P2-001-QLatin1String中文比较失效.md) |
| P2-002 | P2 MinerU 文档导入 | src/plugins/parser/mineru_parser | build | major | 解析插件 qobject_cast 失败 | 2026-12-25 | [P2-002](./P2-MinerU文档导入/P2-002-QObject派生接口的插件Q_INTERFACES.md) |
| P2-003 | P2 MinerU 文档导入 | src/plugins/extractor + mineru_parser | run | major | 选项粘连误判 + 页数恒为 0 | 2026-12-25 | [P2-003](./P2-MinerU文档导入/P2-003-MinerU紧凑排版与页数统计.md) |
