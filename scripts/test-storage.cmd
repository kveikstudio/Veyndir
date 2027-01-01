@echo off
setlocal
cd /d "%~dp0.."
for /f "usebackq tokens=*" %%I in (`"%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VSROOT=%%I"
if not defined VSROOT exit /b 1
call "%VSROOT%\VC\Auxiliary\Build\vcvars64.bat" || exit /b 1
set "PATH=%CD%\.build\compiler\bin;%CD%\.build\llvm-mingw-20261215-ucrt-x86_64\bin;%PATH%"
set "LOCALAPPDATA=%TEMP%\Veyndir-Build"
if not exist "%LOCALAPPDATA%" mkdir "%LOCALAPPDATA%"
pwsh -NoProfile -File scripts\probe.ps1 %*
exit /b %errorlevel%
