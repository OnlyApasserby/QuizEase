# QuizEase

插件化练习平台：从 PDF / Word / Excel 文档提取题目入库，支持单选、多选、判断、填空、简答、证明六种题型的作答与练习。

- 架构与用户确认决策：[docs/architecture.md](./docs/architecture.md)
- 构建与测试：[docs/build.md](./docs/build.md)
- 文档入口：[docs/README.md](./docs/README.md)

## 当前进度

- P1 核心练习闭环：**已验收**（插件化骨架、6 题型作答控件与判分、SQLite 题库、客观题计分、主观题只标记是否做过、手工添加题目）。
- P2 MinerU 文档导入：**已验收**（`mineru_parser` + `question_extractor` 插件、导入向导预览校对入库、8 插件运行期加载）。
- P3 起：主观题自评、错题本、会话恢复与统计。

导入文档时请设置环境变量 `MINERU_TOKEN`（或在「设置 → MinerU Token」中填写），支持 PDF / Word / Excel / PPT / 图片。

## 快速构建

```
powershell -ExecutionPolicy Bypass -File "C:\Users\19117\.codebuddy\skills\qt-msvc-cmake\scripts\build.ps1" -SourceDir "f:\quizease" -BuildDir "build" -Generator VS -Config Release
& "C:\Program Files\CMake\bin\ctest.exe" --test-dir "f:\quizease\build" -C Release --output-on-failure --timeout 600
```

运行 `build/bin/QuizEase.exe`；题库 `quiz_ease.db` 与 exe 同目录，题型插件位于 `build/bin/plugins/`。

## 协议

MIT（见 [LICENSE](./LICENSE)）。
