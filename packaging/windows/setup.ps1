# NEXUS Studio — установка зависимостей для сборки на Windows 10/11 x64.
# Запуск (PowerShell от обычного пользователя):  powershell -ExecutionPolicy Bypass -File packaging\windows\setup.ps1
$ErrorActionPreference = 'Stop'
function Have($c) { return [bool](Get-Command $c -ErrorAction SilentlyContinue) }

Write-Host '== NEXUS Studio: проверка и установка зависимостей ==' -ForegroundColor Cyan
if (-not (Have 'winget')) { throw 'Не найден winget. Установите «Установщик приложений» из Microsoft Store и повторите.' }

if (-not (Have 'cmake')) { winget install --id Kitware.CMake -e --accept-package-agreements --accept-source-agreements }
if (-not (Have 'ninja')) { winget install --id Ninja-build.Ninja -e --accept-package-agreements --accept-source-agreements }
if (-not (Have 'ffmpeg')) {
    Write-Host 'FFmpeg не найден — он нужен только для экспорта MP4. Устанавливаю (Gyan.FFmpeg).' -ForegroundColor Yellow
    winget install --id Gyan.FFmpeg -e --accept-package-agreements --accept-source-agreements
}

# Компилятор: Visual Studio 2022 Build Tools с компонентом C++
$vswhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
$hasMsvc = (Test-Path $vswhere) -and (& $vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath)
if (-not $hasMsvc) {
    Write-Host 'Устанавливаю Visual Studio 2022 Build Tools (C++)...' -ForegroundColor Yellow
    winget install --id Microsoft.VisualStudio.2022.BuildTools -e --override '--quiet --wait --add Microsoft.VisualStudio.Workload.VCTools --includeRecommended'
}

# Qt 6 через aqtinstall (официальные бинарные сборки Qt, LGPL)
if (-not (Have 'python')) { winget install --id Python.Python.3.12 -e --accept-package-agreements --accept-source-agreements }
$qtRoot = if ($env:NEXUS_QT_ROOT) { $env:NEXUS_QT_ROOT } else { 'C:\Qt' }
if (-not (Test-Path "$qtRoot\6.*\msvc2022_64")) {
    python -m pip install --user aqtinstall
    python -m aqt install-qt windows desktop 6.7.3 win64_msvc2022_64 -O $qtRoot
}
$qtDir = (Get-ChildItem "$qtRoot\6.*\msvc2022_64" | Sort-Object Name | Select-Object -Last 1).FullName
[Environment]::SetEnvironmentVariable('NEXUS_QT_DIR', $qtDir, 'User')
Write-Host "Qt: $qtDir" -ForegroundColor Green
Write-Host 'Готово. Перезапустите терминал и выполните packaging\windows\build_release.bat' -ForegroundColor Green
