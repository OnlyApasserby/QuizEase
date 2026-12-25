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
| P2 | MinerU 文档导入（PDF/Word/Excel 解析 + 题目抽取 + 预览校对入库） | main | 未开始 | ./P2-MinerU文档导入/ |
| P3 | 主观题自评、错题本、会话恢复与统计 | main | 未开始 | ./P3-练习增强/ |
| P4 | 题型/解析规则完善、导入导出与打包发布 | main | 未开始 | ./P4-完善与发布/ |

## By phase

### P1 核心练习闭环

- [P1-001](./P1-核心练习闭环/P1-001-空QString绑定NOT NULL列.md) — 空 QString 绑定导致 NOT NULL 约束失败

## All entries

| ID | Phase | Module | Layer | Severity | Symptom | Date | Link |
|---|---|---|---|---|---|---|---|
| P1-001 | P1 核心练习闭环 | src/core/QuestionDao.cpp | test | minor | NOT NULL constraint failed | 2026-12-25 | [P1-001](./P1-核心练习闭环/P1-001-空QString绑定NOT NULL列.md) |
