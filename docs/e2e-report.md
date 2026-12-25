# QuizEase 实际链路测试报告（MinerU 文档导入）

- 测试日期：2026-12-25
- 环境基线：MSVC 18 / `cl 19.52` + Qt 6.8.4（`D:/Qt-debug`，Release）+ CMake 4.4.2 + Ninja 1.13.2
- 鉴权：环境变量 `MINERU_TOKEN`（已设置，长度 51）
- 测试样本：`test_PDF/Test1_试卷.pdf`（12 页）、`test_PDF/Test1_评分标准.pdf`（4 页）
- 测试工具：`tests/e2e_mineru.exe`（手动运行，不纳入 CTest，避免依赖网络与配额；支持传入 `.md` 缓存复用已解析 Markdown 以零配额复测抽取器）

## 1. 链路与复现命令

加载真实插件 `mineru_parser.dll` + `question_extractor.dll`，执行 `MinerU v4 云端解析 → full.md → 规则切题 → 候选题` 全链路。

```
cd build/bin
QT_FORCE_STDERR_LOGGING=1 MINERU_TOKEN="<token>" ./e2e_mineru.exe "../../test_PDF/Test1_试卷.pdf"
# 零配额复测抽取器（复用已缓存 Markdown）：
QT_FORCE_STDERR_LOGGING=1 ./e2e_mineru.exe "<缓存 .md 路径>"
```

## 2. MinerU 云端解析结果

| 文档 | 页数 | Markdown 字符数 | 进度链 |
|---|---|---|---|
| `Test1_试卷.pdf` | 12 | 13,714 | 申请链接 → 直传 → 等待接收 → 11/12 页 → 下载 ZIP → 提取 full.md → 完成 |
| `Test1_评分标准.pdf` | 4 | 13,491 | 同上（3/4 页） |

两份 PDF 均解析成功，无鉴权/超时/配额错误；修复前 `pageCount` 恒为 0（MinerU `done` 状态不返回 `total_pages`），修复后实测正确返回 12 / 4。

## 3. 题目抽取结果（试卷 PDF）

| 版本 | 候选题总数 | 单选题 | 简答题 | 4 选项完整题 | 5+ 选项（误拆） | 1–3 选项（漏拆） |
|---|---|---|---|---|---|---|
| 修复前（v1） | 160 | 31 | 129 | 22 | 3 | 15 |
| 行内断行初版（v2） | 164 | 89 | 75 | 85 | 4 | 0 |
| 加英文负向断言（v3，已弃用） | 164 | 83 | 81 | 69 | 1 | 19 |
| **最终版（v4，SQL 白名单保护）** | **164** | **89** | **75** | **88** | **1** | **0** |

- 4 选项完整题从 22 道提升到 88 道；单选题从 31 道提升到 89 道。
- v3 因 `(?<![A-Za-z])` 把 OCR 粘连的 `ALLC、DESC`、`INTB、VARC` 漏拆，已弃用；v4 用 SQL 关键字白名单保护 `DELETE、UPDATE` 等，兼顾两者。

## 4. 实测发现并修复的问题（详见 P2-003）

1. **页数恒为 0**：`MineruParserPlugin` 缓存轮询阶段的 `total_pages`，`done` 时兜底。
2. **紧凑排版粘连**：MinerU 把 `A、…B、…C、…D、` 挤在同一行、题号粘连在选项后（如 `…唯一索引4、下列…`）。新增 `normalizeLayout()` 做行内断行 + SQL 关键字白名单保护。
3. **转义还原顺序**：`cleanLine` 先还原 `\*` 等反斜杠转义，再去除强调标记，避免选项 `*` 丢失。

## 5. 回归验证

- 构建：`build/`（复用，VS 18 2026，Release）0 错误，8 个插件 DLL 全部生成并能经 `qobject_cast` 识别。
- CTest：`tst_grading`、`tst_database`、`tst_extractor` 全部通过（3/3）。
- 真实往返：对评分标准 PDF 再跑一次 MinerU，确认 `pages=4`。
- 提交：`3496a20`（已推送 `origin/main`）。

## 6. 未覆盖与后续

- **答案表解析与跨文档合并**：`Test1_评分标准.pdf` 中选择题答案以 HTML `<table>` 形式给出（题号 1–90 对应 A–D），SQL 操作题参考答案为正文段落（抽取 20 条）。试卷 PDF 本身不含答案，故全部 164 道候选题仍带「缺少客观题答案，请人工校对」告警——契合「解析预览 + 人工校对」设计，但尚无自动填答案能力。
- 判断题、填空题在本样本中未出现 `A.正确/B.错误` 或 `____` 结构特征，按规则归入简答题待人工校对。
- 待用户确认方向：A. 扩展 HTML 答案表解析 + 试卷/评分标准按题号合并答案；B. 保持人工校对，进入 P3（主观题自评、错题本、会话恢复与统计）。
