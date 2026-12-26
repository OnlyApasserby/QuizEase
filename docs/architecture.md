# QuizEase 架构方案与用户确认结论

- 确认日期：2026-12-25
- 确认人：用户
- 环境基线（实跑 `qt-msvc-cmake/scripts/verify-env.ps1`）：MSVC 18 / `cl 19.52` + Qt 6.8.4（`D:/Qt-debug`，debug_and_release 双配置）+ CMake 4.4.2 + Ninja 1.13.2；无 `QtWebEngineWidgets`、无 `QtPdf`。

## 1. 项目目标

本地桌面练习平台：从 PDF / Word / Excel 文档中提取题目入库，使用 Qt6 的 `QCheckBox` / `QLineEdit` / `QRadioButton` / `QTextEdit` 实现单选、多选、判断、填空、简答、证明六种题型的作答与练习。

## 2. 用户确认的关键决策

| # | 决策项 | 结论 |
|---|---|---|
| 1 | 解析目标 | 从文档中**提取题目入库**（非资料阅读） |
| 2 | 解析技术路线 | **MinerU 云端 API**（v4 精准解析），读取环境变量 `MINERU_TOKEN` 鉴权 |
| 3 | 主观题判分 | **只标记是否做过，不评分、不计入总成绩**；仅客观题记录评分 |
| 4 | 整体架构 | **插件化架构**（宿主 + 显式契约 + 独立插件目标） |
| 5 | 阶段划分 | 主阶段 `P1`–`P4`（见 `pitfalls/index.md` 阶段表） |
| 6 | 数据目录 | **题库数据与 portable 发布产物存放在同一目录**（即 exe 所在目录，非 `%APPDATA%`） |
| 7 | 公式/LaTeX | **纯文本 LaTeX 展示**，必要时借助 Jupyter Notebook 单独实现渲染/辅助，不进 Qt 主程序 |
| 8 | LPP 授权 | `references/LearningPathPlanner` 是**用户个人项目，可直接拷贝源码**（无第三方授权风险） |

## 3. 模块划分与依赖方向

```
src/
├── host/         宿主：主窗口、练习会话调度、导入向导、插件加载器、配置
├── api/          契约层：IParserPlugin / IAnswerWidget / IGrader / IPlugin 抽象基类与数据结构
├── core/         共享实现：Question 模型、SQLite DAO、MinerU 客户端（拷贝自 LPP 并改造）
└── plugins/
    ├── mineru_parser/       IDocumentParser 实现：PDF/DOC/DOCX/XLS/XLSX → Markdown
    ├── question_extractor/  从 Markdown 切题并识别题型/答案/解析
    ├── answer_widgets/      IAnswerWidget 实现：6 种题型作答控件
    └── graders/             IGrader 实现：客观题自动判分 + 主观题「是否做过」标记
```

依赖方向（硬约束）：

```
plugins/*  ──→  api  ──→  Qt 标准模块
host       ──→  api
host       ──→  core（数据层共享实现）
host       ──→  plugins/*   （仅运行期按契约加载，编译期不链接具体插件实现）
plugins/*  ──→  host        （禁止反向依赖）
```

## 4. 契约摘要（`src/api/`）

- `IParserPlugin`：`supportedExtensions()` / `canParse(path)` / `parse(path, progress, cancel) → ParseResult`（统一产出 Markdown + 页码等元信息）。
- `IQuestionExtractor`：`extract(markdown) → QList<QuestionCandidate>`；按题号、`A./B.` 选项、`答案：`、`解析：` 规则切题。
- `IAnswerWidget`：`createWidget(parent)` / `collectAnswer() → AnswerValue` / `restoreAnswer()` / `setReadOnly()`；每种题型一个实现。
- `IGrader`：`grade(Question, AnswerValue) → GradeResult`；客观题精确判分（多选集合相等、填空归一化），主观题仅返回 `answered` 标记、不计分。

统一数据模型 `Question`：
`{id, type, stem, options, answerSpec, analysis, score, difficulty, tags, sourceRef}`。
`QuestionType` 六值：`Single / Multiple / Judge / FillBlank / ShortAnswer / Proof`。

## 5. 插件发现与降级

- 宿主内建插件注册表（静态注册 + 元数据），按契约接口实例化；不硬编码具体控件/解析分支。
- 无可用解析插件时导入功能禁用并给出明确提示；无可用题型插件时对应题型不显示。
- 题库 SQLite 文件与 portable 产物同目录：`<exe 所在目录>/quiz_ease.db`（portable 版即 `dist/QuizEase-<ver>-portable/quiz_ease.db`）。

## 6. 判分口径

- 客观题（单选、多选、判断、填空）：自动判分，计入总成绩；多选按集合相等，填空可配置忽略大小写/空白。
- 主观题（简答、证明）：仅记录 `attempted`（是否做过）与作答文本，展示参考答案/评分要点供自评，**不评分、不计入总成绩**。
- 成绩统计只基于客观题得分与正确率。

## 7. 解析管线（P2）

```
PDF/DOC/DOCX/XLS/XLSX → MinerU v4 云端 API → full.md + JSON
   → 题目抽取器（规则切题）→ 解析预览 + 人工校对 → 入库 SQLite
```

MinerU 链路：`POST /file-urls/batch` → `PUT` 签名 URL 直传 → `GET /extract-results/batch/{batch_id}` 轮询 → 下载 ZIP 用 Qt 私有类 `QZipReader` 解压取 `full.md`。Token 读取顺序：`qEnvironmentVariable("MINERU_TOKEN")` → 设置页/QSettings。注意：当前会话未检测到该环境变量，运行前需用户配置。

## 8. UI 外观

严格遵循 `qt-ui` 规范：全局黑底白字默认样式表 `resources/qt-ui/default.qss`（直接拷贝自 LPP，同源调色板），`main()` 先设 `Fusion` 再注入样式表，业务代码无硬编码颜色、无局部 `setStyleSheet`。

## 9. 复用 LPP 源码清单（用户个人项目，允许拷贝）

| 来源 | 用途 | 改造点 |
|---|---|---|
| `CMakeLists.txt` / `CMakePresets.json` | 构建骨架 | 重组为插件化多目标 |
| `resources/qt-ui/default.qss` | 全局样式 | 原样拷贝 |
| `src/core/Database.*` | SQLite 连接与脚本执行 | 复用；数据库路径改为 exe 同目录 |
| `src/data/QuizDao.*` | 题目/作答/尝试 DAO | 扩展为 6 题型 + 主观题 attempted 字段 |
| `src/services/QuizManager.*` | 判分 | 扩展：客观题判分 + 主观题只标记 |
| `src/services/MineruService.*` | MinerU 客户端 | 迁入 `mineru_parser` 插件，Token 优先读环境变量 |
| `src/ui/QuizDialog.*` | 答题对话框 | 重构为宿主 + 6 题型 `IAnswerWidget` 插件 |
| `src/core/Types.*` / `sql/schema.sql` | 数据结构与建表 | 扩展 6 题型、答案结构、attempted 标记 |

## 9.1 实施修订记录

- 2026-12-25（P2）：契约落地时把「作答控件」与「判分规则」合并为单一 `IQuestionTypePlugin`（题型插件内聚 UI 与判分），6 个题型各一个 `qt_add_plugin` 目标；另加 `mineru_parser`、`question_extractor` 两个插件，共 8 个插件 DLL。未改变模块边界与依赖方向。
- 2026-12-25（P2 答案合并 + P3）：`IQuestionExtractor` 增加 `extractAnswers()` / `mergeAnswers()`；`QuestionCandidate` / `AnswerEntry` 增加 `number` 与 `section`（分节分类：choice / judged / fillblank / subjective / unknown）。答案合并按「分节 + 题号」匹配，主观题只填参考答案、不评分。
- 2026-12-25（P3）：schema 新增 `subjective_assessments`（主观题自评等级）、`wrong_questions`（错题本）、`session_state`（恢复位置），均由 `ensureSchema()` 幂等建表，不改动已有列；`QuestionDao` 增加会话恢复、自评、错题本与统计接口；宿主新增自评控件、错题练习筛选与统计对话框。
- 2026-12-25（P4）：抽取器增强粘连题号拆分（仅 `N=当前题号+1` 且无前导零）、选项跨行续行、全角选项/填空识别；`QuestionDao` 增加题库 JSON 往返导入导出（`format=quizease-bank, version=1`，去重与事务）；主窗口增加导入/导出入口；`QuizEase.exe --version` 输出版本；新增 `scripts/package.ps1`、`scripts/QuizEase.nsi` 产出 portable 目录/zip 与 NSIS 安装包到 `dist/`。
- 2026-12-25（EX1）：题库增加新增/修改/删除/搜索（`QuestionDao::addBank/updateBank/deleteBank/searchBanks`）与题目搜索、随机抽题；新增 `PaperTemplates` 内置组卷模板与 `PaperDialog` 抽题组卷，试卷题号与标题存入 `session_papers` 支持会话恢复；错题本增加分类与标签（`wrong_questions.category/tags`，旧库由 `ensureSchema` 增量补列）及 `WrongBookDialog` 管理界面；存储演进评估见 `docs/storage-evaluation.md`（不切换 MySQL，保留 DAO 边界/JSON 导出/可移植表结构）。
- 2026-12-25（EX2）：题库练习客观题评分后直接展示正确答案（选项字母+内容/判断词）并保留解析；组卷练习改为草稿模式（`paper_drafts` 随时保存/自动保存），`session_papers` 增加 `time_limit_seconds/started_at`（旧库增量补列），`PaperDialog` 提供内置默认时间（题数×1.5）与推算时间（客观 1 分钟/题、主观 5 分钟/题）及自定义时间；组卷仅在全题作答后点击「提交试卷」或倒计时结束（自动提交已作答题目、未作答不计错）时结束，组卷模式禁用提前结束/重开/导入；选择/判断题未选择时提示作答不判错；新增 `QuestionLink` 纯函数拼接 `https://chat.deepseek.com/?q=...&autosend=1&search=1` 与 `BrowserLauncher`（Edge 优先、系统浏览器回退），仅题库练习/错题练习启用（组卷模式禁用）。
- 2026-12-25（EX2 补充）：「题库」菜单提供「结束组卷练习」入口（仅组卷模式可用），点击确认「是否要终止练习」后调用 `QuestionDao::abandonSession()` 删除当前未完成会话及其级联的 `session_papers/paper_drafts/练习记录`，恢复普通题库练习；不评分、不写 `practice_answers`、不记录错题、不计入统计。

## 10. 用户确认记录

- Confirmed by user: YES
- Date: 2026-12-25
- 用户逐项确认：阶段划分 P1–P4、仅客观题计分（主观题只标记是否做过）、题库与 portable 同目录、纯文本 LaTeX（必要时 Jupyter 单独实现）、插件化架构、MinerU 云端 API + `MINERU_TOKEN`、LPP 个人项目可直接拷贝源码。
