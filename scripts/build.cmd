@echo off
setlocal
cd /d "%~dp0.."
for /f "usebackq tokens=*" %%I in (`"%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VSROOT=%%I"
if not defined VSROOT exit /b 1
call "%VSROOT%\VC\Auxiliary\Build\vcvars64.bat" || exit /b 1
set "PATH=%CD%\.build\compiler\bin;%CD%\.build\llvm-mingw-20261215-ucrt-x86_64\bin;%PATH%"
set "LOCALAPPDATA=%TEMP%\Veyndir-Build"
if not exist "%LOCALAPPDATA%" mkdir "%LOCALAPPDATA%"
if /i "%~1"=="shots" (
  if not exist ".shots" mkdir ".shots"
  xcopy src .shots\src\ /E /I /Y >nul || exit /b 1
  xcopy assets .shots\assets\ /E /I /Y >nul || exit /b 1
  copy /y package.blood .shots\ >nul || exit /b 1
  pwsh -NoProfile -File scripts\shots.ps1 -Root .shots || exit /b 1
  pushd .shots
  pwsh -NoProfile -File ..\scripts\compile.ps1 -Output ..\Veyndir-Shots.exe || exit /b 1
  popd
  exit /b 0
)
pwsh -NoProfile -File scripts\compile.ps1 || exit /b 1
blood test --engine vm --offline || exit /b 1
if not exist .build\regex\src mkdir .build\regex\src
copy /y tests\regex\package.blood .build\regex\ >nul || exit /b 1
copy /y tests\regex\src\main.blood .build\regex\src\ >nul || exit /b 1
copy /y src\regex.blood .build\regex\src\ >nul || exit /b 1
pushd .build\regex
blood build veyndir.main -o test-regex.exe --release --opt s || exit /b 1
test-regex.exe || exit /b 1
popd
