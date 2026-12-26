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
| P3 | 主观题自评、错题本、会话恢复与统计 | main | 已实现（待验收） | ./P3-练习增强/ |
| P4 | 题型/解析规则完善、导入导出与打包发布 | main | 已实现（待验收） | ./P4-完善与发布/ |
| EX1 | 题库与错题本管理增强（题库 CRUD/搜索、模板抽题组卷、错题分类标签、MySQL 迁移评估） | extended | 已实现（待验收） | ./EX1-题库与错题本增强/ |
| EX2 | 答题交互增强（评分直出答案、组卷草稿/限时提交、未作答拦截、网页端提问） | extended | 已实现（待验收） | ./EX2-答题交互增强/ |

## By phase

### P1 核心练习闭环

- [P1-001](./P1-核心练习闭环/P1-001-空QString绑定NOT NULL列.md) — 空 QString 绑定导致 NOT NULL 约束失败

### P2 MinerU 文档导入

- [P2-001](./P2-MinerU文档导入/P2-001-QLatin1String中文比较失效.md) — QLatin1String 包裹中文导致比较恒为假
- [P2-002](./P2-MinerU文档导入/P2-002-QObject派生接口的插件Q_INTERFACES.md) — QObject 派生接口的插件 Q_INTERFACES 声明
- [P2-003](./P2-MinerU文档导入/P2-003-MinerU紧凑排版与页数统计.md) — MinerU 紧凑排版粘连与页数统计为 0（真实 PDF 实测）

### P3 练习增强

- [P3-001](./P3-练习增强/P3-001-答案表分节题号与边界.md) — 答案表跨文档合并：分节题号重复与分节边界污染
- [P3-002](./P3-练习增强/P3-002-插件契约扩展未声明override.md) — 扩展插件纯虚接口后未在插件头声明 override

### P4 完善与发布

- [P4-001](./P4-完善与发布/P4-001-粘连题号拆分误伤前导零列表.md) — 粘连题号拆分误伤前导零编号列表
- [P4-002](./P4-完善与发布/P4-002-PowerShell脚本UTF8无BOM解析失败.md) — PowerShell 5.1 读取无 BOM 的 UTF-8 脚本失败
- [P4-003](./P4-完善与发布/P4-003-GUI程序版本输出捕获.md) — GUI 子系统 exe 的 --version 输出无法被直接捕获

### EX1 题库与错题本增强

- [EX1-001](./EX1-题库与错题本增强/EX1-001-旧库错题表增量迁移.md) — 旧库 wrong_questions 表缺少分类/标签列需增量迁移
- [EX1-002](./EX1-题库与错题本增强/EX1-002-测试类型名未限定编译失败.md) — 测试文件使用未限定类型名导致编译失败

### EX2 答题交互增强

- [EX2-001](./EX2-答题交互增强/EX2-001-组卷表增量迁移.md) — 扩展 session_papers 表需兼容 EX1 旧库
- [EX2-002](./EX2-答题交互增强/EX2-002-共享测试库activeSession断言.md) — 共享测试数据库不能假定 activeSession 为 0

## All entries

| ID | Phase | Module | Layer | Severity | Symptom | Date | Link |
|---|---|---|---|---|---|---|---|
| P1-001 | P1 核心练习闭环 | src/core/QuestionDao.cpp | test | minor | NOT NULL constraint failed | 2026-12-25 | [P1-001](./P1-核心练习闭环/P1-001-空QString绑定NOT NULL列.md) |
| P2-001 | P2 MinerU 文档导入 | src/plugins/extractor/question_extractor | test | major | 中文标签比较失效导致答案错位 | 2026-12-25 | [P2-001](./P2-MinerU文档导入/P2-001-QLatin1String中文比较失效.md) |
| P2-002 | P2 MinerU 文档导入 | src/plugins/parser/mineru_parser | build | major | 解析插件 qobject_cast 失败 | 2026-12-25 | [P2-002](./P2-MinerU文档导入/P2-002-QObject派生接口的插件Q_INTERFACES.md) |
| P2-003 | P2 MinerU 文档导入 | src/plugins/extractor + mineru_parser | run | major | 选项粘连误判 + 页数恒为 0 | 2026-12-25 | [P2-003](./P2-MinerU文档导入/P2-003-MinerU紧凑排版与页数统计.md) |
| P3-001 | P3 练习增强 | src/plugins/extractor/question_extractor | run | major | 分节题号重复导致答案串号、分节边界污染题干 | 2026-12-25 | [P3-001](./P3-练习增强/P3-001-答案表分节题号与边界.md) |
| P3-002 | P3 练习增强 | src/plugins/extractor/question_extractor | build | minor | 插件抽象类无法实例化 | 2026-12-25 | [P3-002](./P3-练习增强/P3-002-插件契约扩展未声明override.md) |
| P4-001 | P4 完善与发布 | src/plugins/extractor/question_extractor | run | major | 前导零编号被误拆为新题 | 2026-12-25 | [P4-001](./P4-完善与发布/P4-001-粘连题号拆分误伤前导零列表.md) |
| P4-002 | P4 完善与发布 | scripts/package.ps1 | build | minor | PowerShell 5.1 解析中文脚本乱码报错 | 2026-12-25 | [P4-002](./P4-完善与发布/P4-002-PowerShell脚本UTF8无BOM解析失败.md) |
| P4-003 | P4 完善与发布 | scripts/package.ps1 + host/main.cpp | run | minor | GUI exe --version 输出捕获为空 | 2026-12-25 | [P4-003](./P4-完善与发布/P4-003-GUI程序版本输出捕获.md) |
| EX1-001 | EX1 题库与错题本增强 | src/core/Database.cpp + sql/schema.sql | run | major | 旧库缺 category/tags 列查询失败 | 2026-12-25 | [EX1-001](./EX1-题库与错题本增强/EX1-001-旧库错题表增量迁移.md) |
| EX1-002 | EX1 题库与错题本增强 | tests/tst_database.cpp | build | minor | 未限定类型名导致编译失败 | 2026-12-25 | [EX1-002](./EX1-题库与错题本增强/EX1-002-测试类型名未限定编译失败.md) |
| EX2-001 | EX2 答题交互增强 | src/core/Database.cpp + sql/schema.sql | run | major | 旧 session_papers 缺时间/开始列 | 2026-12-25 | [EX2-001](./EX2-答题交互增强/EX2-001-组卷表增量迁移.md) |
| EX2-002 | EX2 答题交互增强 | tests/tst_database.cpp | test | minor | 共享测试库 activeSession 断言失败 | 2026-12-25 | [EX2-002](./EX2-答题交互增强/EX2-002-共享测试库activeSession断言.md) |
