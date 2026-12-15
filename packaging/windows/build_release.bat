@echo off
setlocal enableextensions
rem NEXUS Studio — Release-сборка + портативная версия (zip). Запускать из любого места.
cd /d "%~dp0\..\.."
if "%NEXUS_QT_DIR%"=="" (
  for /d %%D in (C:\Qt\6.*) do if exist "%%D\msvc2022_64" set "NEXUS_QT_DIR=%%D\msvc2022_64"
)
if "%NEXUS_QT_DIR%"=="" ( echo [ОШИБКА] Не найден Qt. Запустите packaging\windows\setup.ps1 или задайте NEXUS_QT_DIR. & exit /b 1 )

set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
for /f "usebackq tokens=*" %%i in (`"%VSWHERE%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VSDIR=%%i"
if "%VSDIR%"=="" ( echo [ОШИБКА] Не найден Visual Studio C++ Build Tools. & exit /b 1 )
call "%VSDIR%\VC\Auxiliary\Build\vcvars64.bat" || exit /b 1

set "PATH=%NEXUS_QT_DIR%\bin;%PATH%"
cmake -S . -B build-release -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH="%NEXUS_QT_DIR%" || exit /b 1
cmake --build build-release || exit /b 1
ctest --test-dir build-release --output-on-failure || (
  ctest --test-dir build-release --rerun-failed -V > tests_failed.log 2>&1
  if not "%NEXUS_ALLOW_TEST_FAIL%"=="1" exit /b 1
  echo [ВНИМАНИЕ] Часть тестов не прошла, но сборка продолжается.
)

set "OUT=dist\NexusStudio"
if exist dist rmdir /s /q dist
mkdir "%OUT%" & mkdir "%OUT%\plugins"
copy build-release\NexusStudio.exe "%OUT%\" >nul
mkdir "%OUT%\NexusEngine"
if exist build-release\engine\nexus_demo2d.exe copy build-release\engine\nexus_demo2d.exe "%OUT%\NexusEngine\" >nul
if exist build-release\engine\nexus_demo3d.exe copy build-release\engine\nexus_demo3d.exe "%OUT%\NexusEngine\" >nul
copy engine\README.md "%OUT%\NexusEngine\README.md" >nul

rem ---- Игра "Маяк на краю тумана" (папка Game: exe + assets + README)
mkdir "%OUT%\Game"
if exist build-release\game\nexus_adventure.exe copy build-release\game\nexus_adventure.exe "%OUT%\Game\" >nul
xcopy /E /I /Y /Q game\assets "%OUT%\Game\assets" >nul
copy game\README.md "%OUT%\Game\README.md" >nul
if exist build-release\plugins\nexus_example_star.dll copy build-release\plugins\nexus_example_star.dll "%OUT%\plugins\" >nul
"%NEXUS_QT_DIR%\bin\windeployqt.exe" --release --no-translations --no-system-d3d-compiler --no-opengl-sw "%OUT%\NexusStudio.exe" || exit /b 1
copy README.md "%OUT%\" >nul & xcopy /e /i /y LICENSES "%OUT%\LICENSES" >nul
rem Маркер портативного режима: настройки и автосохранение хранятся рядом с программой
type nul > "%OUT%\portable.flag"
powershell -NoProfile -Command "Compress-Archive -Path '%OUT%\*' -DestinationPath 'dist\NexusStudio-portable.zip' -Force" || exit /b 1
echo.
echo Готово: dist\NexusStudio\NexusStudio.exe и dist\NexusStudio-portable.zip
where iscc >nul 2>nul && ( iscc packaging\windows\installer.iss && echo Установщик: dist\NexusStudio-Setup.exe ) || echo Inno Setup не найден — установщик пропущен ^(winget install JRSoftware.InnoSetup^).
endlocal
