#requires -Version 5.1
<#
.SYNOPSIS
  打包 QuizEase Release 产物：portable 目录 + portable zip + NSIS 安装包。
.DESCRIPTION
  复用已有 build/ 目录，不重新配置构建目录。产物只写入 dist/。
  依赖：windeployqt（Qt 6.8.4）与 NSIS（makensis，可选；缺失时跳过安装包）。
#>
param(
    [string]$Version = "1.0.0",
    [ValidateSet("Release", "Debug")]
    [string]$Config = "Release",
    [string]$BuildDir = "",
    [string]$QtBin = "D:\Qt-debug\bin",
    [string]$OutDir = "",
    [switch]$SkipInstaller
)

$ErrorActionPreference = "Stop"

$root = (Resolve-Path (Join-Path $PSScriptRoot "..")).Path
if ([string]::IsNullOrWhiteSpace($BuildDir)) { $BuildDir = Join-Path $root "build" }
if ([string]::IsNullOrWhiteSpace($OutDir)) { $OutDir = Join-Path $root "dist" }
$buildFull = [System.IO.Path]::GetFullPath($BuildDir)
$outFull = [System.IO.Path]::GetFullPath($OutDir)
$binDir = Join-Path $buildFull "bin"
$exe = Join-Path $binDir "QuizEase.exe"
$pluginDir = Join-Path $binDir "plugins"
$windeployqt = Join-Path $QtBin "windeployqt.exe"

if (-not (Test-Path $exe)) { throw "未找到构建产物：$exe（请先完成 Release 构建）" }
if (-not (Test-Path $pluginDir)) { throw "未找到插件目录：$pluginDir" }
if (-not (Test-Path $windeployqt)) { throw "未找到 windeployqt：$windeployqt" }

$stageName = "QuizEase-$Version-win64-portable"
$stage = Join-Path $outFull $stageName
$zipPath = Join-Path $outFull "$stageName.zip"
$setupPath = Join-Path $outFull "QuizEase-$Version-win64-setup.exe"

# 安全检查：清理/写入必须限定在 dist 目录内
if (-not $stage.StartsWith($outFull, [System.StringComparison]::OrdinalIgnoreCase)) {
    throw "非法的输出目录：$stage"
}
New-Item -ItemType Directory -Force -Path $outFull | Out-Null
if (Test-Path $stage) { Remove-Item -Recurse -Force -Path $stage }
if (Test-Path $zipPath) { Remove-Item -Force -Path $zipPath }
if (Test-Path $setupPath) { Remove-Item -Force -Path $setupPath }

Write-Host "[package] staging: $stage"
New-Item -ItemType Directory -Force -Path $stage | Out-Null
Copy-Item -Path $exe -Destination $stage
$stagePlugins = Join-Path $stage "plugins"
New-Item -ItemType Directory -Force -Path $stagePlugins | Out-Null
Get-ChildItem -Path $pluginDir -Filter "*.dll" | ForEach-Object {
    Copy-Item -Path $_.FullName -Destination $stagePlugins
}
foreach ($doc in @("LICENSE", "README.md")) {
    $src = Join-Path $root $doc
    if (Test-Path $src) { Copy-Item -Path $src -Destination $stage }
}

Write-Host "[package] windeployqt (exe + plugins)"
$stageExe = Join-Path $stage "QuizEase.exe"
& $windeployqt --release --no-translations --no-system-d3d-compiler --no-opengl-sw $stageExe | Out-Null
if ($LASTEXITCODE -ne 0) { throw "windeployqt 失败（退出码 $LASTEXITCODE）" }
$mineruPlugin = Join-Path $stagePlugins "mineru_parser.dll"
if (Test-Path $mineruPlugin) {
    # 插件依赖（Qt6Network / tls 等）不在 exe 的直接导入表中，单独补部署
    & $windeployqt --release --no-translations --no-system-d3d-compiler --no-opengl-sw --dir $stage $mineruPlugin | Out-Null
    if ($LASTEXITCODE -ne 0) { throw "windeployqt(plugin) 失败（退出码 $LASTEXITCODE）" }
}
# 确保不包含本地数据库/调试产物
Get-ChildItem -Path $stage -Filter "quiz_ease.db*" -ErrorAction SilentlyContinue | Remove-Item -Force

# 补充 MSVC 运行库（windeployqt 在未设置 VCINSTALLDIR 时可能跳过）
foreach ($rt in @("vcruntime140.dll", "vcruntime140_1.dll", "vcruntime140_threads.dll",
                  "msvcp140.dll", "msvcp140_1.dll", "msvcp140_2.dll")) {
    $dst = Join-Path $stage $rt
    $src = Join-Path "$env:SystemRoot\System32" $rt
    if ((Test-Path $src) -and -not (Test-Path $dst)) { Copy-Item -Path $src -Destination $dst }
}

$pluginCount = (Get-ChildItem -Path $stagePlugins -Filter "*.dll").Count
if ($pluginCount -lt 8) { throw "portable 插件数量不足：$pluginCount（期望 8）" }
if (-not (Test-Path (Join-Path $stage "Qt6Core.dll"))) { throw "portable 缺少 Qt6Core.dll" }
if (-not (Test-Path (Join-Path $stage "sqldrivers\qsqlite.dll"))) { throw "portable 缺少 sqldrivers/qsqlite.dll" }
if (-not (Test-Path (Join-Path $stage "Qt6Network.dll"))) { throw "portable 缺少 Qt6Network.dll" }

Write-Host "[package] verify portable exe --version"
$verFile = [System.IO.Path]::GetTempFileName()
try {
    $stageExe = Join-Path $stage "QuizEase.exe"
    $proc = Start-Process -FilePath $stageExe -ArgumentList "--version" -Wait -PassThru `
        -RedirectStandardOutput $verFile -NoNewWindow
    $versionOut = (Get-Content -Path $verFile -Raw -Encoding UTF8).Trim()
    if ($proc.ExitCode -ne 0) { throw "portable exe --version 失败（退出码 $($proc.ExitCode)）" }
    if ($versionOut -notmatch [regex]::Escape($Version)) {
        throw "portable 版本输出不匹配：$versionOut"
    }
    Write-Host "  -> $versionOut"
} finally {
    if (Test-Path $verFile) { [System.IO.File]::Delete($verFile) }
}

Write-Host "[package] zip: $zipPath"
Compress-Archive -Path $stage -DestinationPath $zipPath -CompressionLevel Optimal
if (-not (Test-Path $zipPath)) { throw "zip 生成失败：$zipPath" }

$creator = Join-Path $PSScriptRoot "QuizEase.nsi"
if (-not $SkipInstaller -and (Test-Path $creator)) {
    $makensis = "D:\Program Files (x86)\NSIS\makensis.exe"
    $cmd = Get-Command "makensis.exe" -ErrorAction SilentlyContinue
    if ($cmd) { $makensis = $cmd.Source }
    if (Test-Path $makensis) {
        Write-Host "[package] NSIS installer: $setupPath"
        & $makensis "/DVERSION=$Version" "/DSOURCE_DIR=$stage" "/DOUTFILE=$setupPath" $creator
        if ($LASTEXITCODE -ne 0) { throw "makensis 失败（退出码 $LASTEXITCODE）" }
        if (-not (Test-Path $setupPath)) { throw "安装包生成失败：$setupPath" }
    } else {
        Write-Warning "未找到 makensis.exe，跳过 NSIS 安装包"
    }
}

Write-Host "[package] done"
foreach ($artifact in @($stage, $zipPath, $setupPath)) {
    if (Test-Path $artifact) {
        $item = Get-Item $artifact
        if ($item.PSIsContainer) {
            $size = (Get-ChildItem -Recurse -File $item.FullName | Measure-Object Length -Sum).Sum
        } else {
            $size = $item.Length
        }
        Write-Host ("  {0}  ({1:N1} MB)" -f $artifact, ($size / 1MB))
    }
}
