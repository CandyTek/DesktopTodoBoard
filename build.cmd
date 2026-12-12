@echo off
setlocal
cd /d "%~dp0"
if defined VSCMD_VER goto :build
for /f "usebackq tokens=*" %%i in (`"%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VSROOT=%%i"
if not defined VSROOT exit /b 1
call "%VSROOT%\Common7\Tools\VsDevCmd.bat" -arch=x64 -host_arch=x64 -no_logo || exit /b 1
:build
rem Keep CMake's /showIncludes prefix and Ninja's compiler output in the same encoding.
for /f "tokens=2 delims=:" %%i in ('chcp') do set "oldcp=%%i"
chcp 65001 >nul
call :compile
set "rc=%errorlevel%"
if defined oldcp chcp %oldcp% >nul
exit /b %rc%

:compile
cmake -S . -B build\Release -G Ninja -DCMAKE_BUILD_TYPE=Release || exit /b 1
cmake --build build\Release || exit /b 1
ctest --test-dir build\Release --output-on-failure || exit /b 1
cmake --install build\Release --prefix dist || exit /b 1
exit /b 0
