param(
    [string]$BuildDir = "build\Release",
    [string]$QtBin = ""
)

$ErrorActionPreference = "Stop"

if (-not (Test-Path (Join-Path $BuildDir "FileDeduperGui.exe"))) {
    throw "未找到 $BuildDir\FileDeduperGui.exe，请先构建 Release 版本。"
}

if ([string]::IsNullOrWhiteSpace($QtBin)) {
    $qmake = (Get-Command qmake -ErrorAction Stop).Source
    $QtBin = Split-Path $qmake -Parent
}

$windeployqt = Join-Path $QtBin "windeployqt.exe"
if (-not (Test-Path $windeployqt)) {
    throw "未找到 $windeployqt，请通过 -QtBin 指定 Qt 的 bin 目录。"
}

& $windeployqt --release --translations zh_CN (Join-Path $BuildDir "FileDeduperGui.exe")

$licenseDir = Join-Path $PSScriptRoot "..\LICENSES"
if (Test-Path $licenseDir) {
    Copy-Item -Path $licenseDir -Destination (Join-Path $BuildDir "LICENSES") -Recurse -Force
}
Write-Host "Qt 运行库已部署到 $BuildDir（仅包含开源模块 Widgets/Core/Gui 所需文件，并附带 LICENSES 目录）。"
