# QuizEase

插件化练习平台：从 PDF / Word / Excel 文档提取题目入库，支持单选、多选、判断、填空、简答、证明六种题型的作答与练习。

- 架构与用户确认决策：[docs/architecture.md](./docs/architecture.md)
- 构建与测试：[docs/build.md](./docs/build.md)
- 文档入口：[docs/README.md](./docs/README.md)

## 当前进度

- P1 核心练习闭环：**已验收**（插件化骨架、6 题型作答控件与判分、SQLite 题库、客观题计分、主观题只标记是否做过、手工添加题目）。
- P2 MinerU 文档导入：**已验收**（`mineru_parser` + `question_extractor` 插件、导入向导预览校对入库、8 插件运行期加载；并已实现 HTML 答案表解析与试卷/评分标准按分节+题号合并答案）。
- P3 练习增强：**已实现（待验收）**（主观题自评、错题本、会话恢复、练习统计）。
- P4 完善与发布：**已实现（待验收）**（解析规则完善、题库 JSON 导入导出、portable zip + NSIS 安装包）。
- EX1 题库与错题本增强：**已实现（待验收）**（题库新增/修改/删除/搜索、模板抽题组卷、错题分类与标签；存储演进评估见 `docs/storage-evaluation.md`）。
- EX2 答题交互增强：**已实现（待验收）**（评分后直出正确答案、组卷草稿随时保存/时间限制/未作答拦截、可确认终止组卷且不记成绩与错题、仅题库与错题练习可网页端提问）。

导入文档时请设置环境变量 `MINERU_TOKEN`（或在「设置 → MinerU Token」中填写），支持 PDF / Word / Excel / PPT / 图片。

## 快速构建

```
powershell -ExecutionPolicy Bypass -File "C:\Users\19117\.codebuddy\skills\qt-msvc-cmake\scripts\build.ps1" -SourceDir "f:\quizease" -BuildDir "build" -Generator VS -Config Release
& "C:\Program Files\CMake\bin\ctest.exe" --test-dir "f:\quizease\build" -C Release --output-on-failure --timeout 600
powershell -ExecutionPolicy Bypass -File "f:\quizease\scripts\package.ps1" -Version 1.0.0 -Config Release
```

运行 `build/bin/QuizEase.exe`；题库 `quiz_ease.db` 与 exe 同目录，题型插件位于 `build/bin/plugins/`。发布产物位于 `dist/`（见 `docs/release.md`）。

## 协议

MIT（见 [LICENSE](./LICENSE)）。
