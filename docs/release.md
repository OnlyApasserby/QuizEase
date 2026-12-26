# Release records

Artifacts are produced only under dist/ (portable zip + NSIS installer).

| Version | Date | Portable | Installer | License | Verification |
|---|---|---|---|---|---|
| 1.0.0 | 2026-12-25 | `dist/QuizEase-1.0.0-win64-portable.zip` (13.0 MB) | `dist/QuizEase-1.0.0-win64-setup.exe` (13.0 MB) | MIT | portable `--version` = `QuizEase 1.0.0`；8 插件 DLL + Qt6Core/Gui/Widgets/Sql/Network + qsqlite/qwindows/tls + MSVC 运行库齐全；zip 41 条目；NSIS 编译成功并实测 `/S /D=...` 静默安装→版本校验→静默卸载；CTest 3/3；e2e 抽取 165 / 答案 165 / 填充 164（1 题缺选项告警） |

## 1.0.0 产物清单

- `dist/QuizEase-1.0.0-win64-portable/`：portable 运行目录（`QuizEase.exe`、`plugins/*.dll`、Qt6 DLL 与 `platforms/`、`sqldrivers/`、`imageformats/`、`styles/`、`tls/`、`networkinformation/`、MSVC 运行库、`LICENSE`、`README.md`；不包含本地 `quiz_ease.db`）。
- `dist/QuizEase-1.0.0-win64-portable.zip`：portable 目录压缩包。
- `dist/QuizEase-1.0.0-win64-setup.exe`：NSIS 安装包（默认安装到 `%LOCALAPPDATA%\Programs\QuizEase`，创建开始菜单/桌面快捷方式与卸载项）。

## 打包命令

```powershell
# 1) Release 构建（复用 build/）
powershell -ExecutionPolicy Bypass -File "C:\Users\19117\.codebuddy\skills\qt-msvc-cmake\scripts\build.ps1" -SourceDir "f:\quizease" -BuildDir "build" -Generator VS -Config Release
# 2) portable + zip + NSIS 安装包（产物只写入 dist/）
powershell -ExecutionPolicy Bypass -File "f:\quizease\scripts\package.ps1" -Version 1.0.0 -Config Release
```

可选参数：`-SkipInstaller` 跳过 NSIS；`-QtBin` 指定 Qt bin 目录；`-OutDir` 指定输出目录（默认 `dist/`）。

## 运行数据位置

题库 SQLite 文件与 portable 产物同目录（`<exe 所在目录>/quiz_ease.db`），安装版位于 `%LOCALAPPDATA%\Programs\QuizEase\quiz_ease.db`；首次启动自动建表并导入示例题库。
