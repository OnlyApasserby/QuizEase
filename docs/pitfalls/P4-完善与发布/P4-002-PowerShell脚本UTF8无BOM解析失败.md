# P4-002 PowerShell 5.1 读取无 BOM 的 UTF-8 脚本失败

- 模块：`scripts/package.ps1`
- 分层：`build`
- 严重度：`minor`

## 问题

用 Windows PowerShell 5.1 执行 `scripts/package.ps1` 时，脚本中的中文注释与字符串按 ANSI/GBK 解码成乱码，导致多处「字符串缺少终止符」「意外的标记」解析错误。

## 原因

Windows PowerShell 5.1 对无 BOM 的 `.ps1` 按系统 ANSI 代码页读取；脚本以 UTF-8 无 BOM 保存后，中文字符被错误解码并破坏引号/花括号配对。

## 解决方案

将 `scripts/package.ps1` 转换为 UTF-8 with BOM（`[System.Text.UTF8Encoding]::new($true)`）；NSIS 脚本 `QuizEase.nsi` 保持纯 ASCII 并声明 `Unicode true`。

## 预防措施

仓库内 `.ps1` 脚本若含中文，必须保存为 UTF-8 BOM；或使用 `pwsh` 7 执行。编辑脚本后检查前三个字节是否为 `EF BB BF`。
