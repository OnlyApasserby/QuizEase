# 构建目录归属与复用记录

复用已有目录；确无匹配目录时才新建，并在此登记（workspace-manage 第 2.2 节、qt-msvc-cmake 第 4.3 节）。

| 构建目录 | 生成器 | 配置 | 用途 | 创建 | 复用 |
|---|---|---|---|---|---|
| `build/` | Visual Studio 18 2026 (x64 多配置) | Release / Debug（同一目录双配置，禁止混用 Qt ABI） | P1 核心练习闭环 | 2026-12-25（工作区原无构建目录） | 后续轮次复用 |

## 构建命令

```
powershell -ExecutionPolicy Bypass -File "C:\Users\19117\.codebuddy\skills\qt-msvc-cmake\scripts\build.ps1" -SourceDir "f:\quizease" -BuildDir "build" -Generator VS -Config Release
```

- 产物：`build/bin/QuizEase.exe`、`build/bin/plugins/*.dll`（六种题型插件）、`build/bin/quiz_ease.db`（首次运行生成，与 exe 同目录）。
- 测试：`& "C:\Program Files\CMake\bin\ctest.exe" --test-dir "f:\quizease\build" -C Release --output-on-failure --timeout 600`
- 打包：`powershell -ExecutionPolicy Bypass -File "f:\quizease\scripts\package.ps1" -Version 1.0.0 -Config Release`（仅读写 `dist/`，详见 `docs/release.md`）。
- 环境基线以实跑 `qt-msvc-cmake/scripts/verify-env.ps1` 为准（MSVC 18 + Qt 6.8.4 debug_and_release @ D:/Qt-debug + CMake 4.4.2）。
