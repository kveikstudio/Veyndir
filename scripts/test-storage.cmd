@echo off
setlocal
cd /d "%~dp0.."
for /f "usebackq tokens=*" %%I in (`"%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VSROOT=%%I"
if not defined VSROOT exit /b 1
call "%VSROOT%\VC\Auxiliary\Build\vcvars64.bat" || exit /b 1
set "PATH=%CD%\.build\compiler\bin;%CD%\.build\llvm-mingw-20261215-ucrt-x86_64\bin;%PATH%"
set "LOCALAPPDATA=%TEMP%\Veyndir-Build"
if not exist "%LOCALAPPDATA%" mkdir "%LOCALAPPDATA%"
rem Run scripts/build.ps1 -CompileOnly once to populate the pinned tools and locale header.
if not exist ".build\compiler\bin\blood.exe" exit /b 1
if not exist "native\locales.generated.h" exit /b 1
for /f %%I in ('pwsh -NoProfile -Command "[guid]::NewGuid().ToString()"') do set "PROBE=.build\storage-%%I"
if not defined PROBE exit /b 1
mkdir "%PROBE%" || exit /b 1
xcopy src "%PROBE%\src" /E /I /Y >nul || exit /b 1
xcopy native "%PROBE%\native" /E /I /Y >nul || exit /b 1
mkdir "%PROBE%\assets" || exit /b 1
copy assets\Veyndir.ico "%PROBE%\assets\Veyndir.ico" >nul || exit /b 1
copy package.blood "%PROBE%\package.blood" >nul || exit /b 1
copy native\native.c "%PROBE%\native\app.c" >nul || exit /b 1
if /i "%~1"=="session" goto session
if /i "%~1"=="video" (
    if not exist "%~f2" exit /b 1
    copy /b "%~f2" "%PROBE%\sample.mp4" >nul || exit /b 1
)
copy /y tests\storage\native.c "%PROBE%\native\native.c" >nul || exit /b 1
copy tests\storage\selection.blood "%PROBE%\src\selection_probe.blood" >nul || exit /b 1
pushd "%PROBE%" || exit /b 1
blood build veyndir.main -o storage.exe --release --opt s
if errorlevel 1 (popd & exit /b 1)
storage.exe
set "RESULT=%ERRORLEVEL%"
if not exist checks.passed set "RESULT=1"
popd
echo Storage checks exited with %RESULT%. Test files remain in %PROBE%.
exit /b %RESULT%

:session
> "%PROBE%\native\native.c" echo #define VEYNDIR_SESSION_PROBE
>> "%PROBE%\native\native.c" echo #include "app.c"
pushd "%PROBE%" || exit /b 1
blood build veyndir.main -o session.exe --release --opt s
if errorlevel 1 (popd & exit /b 1)
popd
pwsh -NoProfile -File scripts\test-session.ps1 -Exe "%PROBE%\session.exe"
exit /b %ERRORLEVEL%
