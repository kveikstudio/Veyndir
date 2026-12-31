@echo off
setlocal
cd /d "%~dp0.."
for /f "usebackq tokens=*" %%I in (`"%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VSROOT=%%I"
if not defined VSROOT exit /b 1
call "%VSROOT%\VC\Auxiliary\Build\vcvars64.bat" || exit /b 1
set "PATH=%CD%\.build\compiler\bin;%CD%\.build\llvm-mingw-20261215-ucrt-x86_64\bin;%PATH%"
set "LOCALAPPDATA=%TEMP%\Veyndir-Build"
if not exist "%LOCALAPPDATA%" mkdir "%LOCALAPPDATA%"
set "BIN=Veyndir.exe"
if not exist assets\Veyndir.ico exit /b 1
if /i "%~1"=="shots" (
  set "BIN=Veyndir-Shots.exe"
  if not exist ".shots\src" mkdir ".shots\src"
  copy /y src\*.blood .shots\src\ >nul
  xcopy native .shots\native\ /E /I /Y >nul || exit /b 1
  if not exist ".shots\assets" mkdir ".shots\assets"
  copy /y assets\Veyndir.ico .shots\assets\ >nul
  copy /y package.blood .shots\ >nul
  echo #define VEYNDIR_SHOTS 1 > .shots\native\native.c
  type native\native.c >> .shots\native\native.c
  pushd .shots
  blood build veyndir.main -o ..\Veyndir-Shots.exe --release --opt s
  if errorlevel 1 exit /b 1
  popd
) else (
  blood build veyndir.main -o Veyndir.exe --release --opt s
  if errorlevel 1 exit /b 1
)
mt.exe -nologo -manifest assets\veyndir.manifest -outputresource:%BIN%;1

if errorlevel 1 exit /b 1
if /i "%~1"=="shots" exit /b 0
blood test --engine vm --offline || exit /b 1
for %%T in (keys login) do (
  cl /nologo /std:c11 /utf-8 /O1 /Fo.build\test-%%T.obj /Fe.build\test-%%T.exe tests\test-%%T.c user32.lib shell32.lib ole32.lib uuid.lib shlwapi.lib advapi32.lib || exit /b 1
  pushd .build
  .\test-%%T.exe || exit /b 1
  popd
)

if not exist .build\regex\src mkdir .build\regex\src
copy /y tests\regex\package.blood .build\regex\ >nul || exit /b 1
copy /y tests\regex\src\main.blood .build\regex\src\ >nul || exit /b 1
copy /y src\regex.blood .build\regex\src\ >nul || exit /b 1
copy /y tests\test-regex.c .build\regex\ >nul || exit /b 1
copy /y native\search\regex.h .build\regex\ >nul || exit /b 1
pushd .build\regex
blood build veyndir.main -o test-regex.exe --release --opt s || exit /b 1
test-regex.exe || exit /b 1
popd
