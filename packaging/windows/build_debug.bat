@echo off
rem Быстрая Debug-сборка с тестами (требует окружения из setup.ps1).
cd /d "%~dp0\..\.."
if "%NEXUS_QT_DIR%"=="" ( echo Задайте NEXUS_QT_DIR или запустите setup.ps1 & exit /b 1 )
for /f "usebackq tokens=*" %%i in (`"%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -property installationPath`) do call "%%i\VC\Auxiliary\Build\vcvars64.bat"
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Debug -DCMAKE_PREFIX_PATH="%NEXUS_QT_DIR%" && cmake --build build && ctest --test-dir build --output-on-failure
