#requires -Version 7.3
# Diagnostic only. Try linking the real application without its native C source.
# The build must already have installed the pinned tools under .build.
param([switch]$RequirePure)
$ErrorActionPreference='Stop'
$root=(Resolve-Path "$PSScriptRoot/..").Path
$work=New-Item -ItemType Directory -Path "$root/.build/no-c-$([guid]::NewGuid())"
Copy-Item "$root/src","$root/assets" -Destination $work -Recurse
$manifest=Get-Content "$root/package.blood" -Raw
$manifest=$manifest -replace 'c_sources:\s*\["native/native\.c"\],\s*',''
if($manifest -match 'c_sources:'){throw 'Review the native source list before running the probe'}
Set-Content "$work/package.blood" $manifest -NoNewline
$script=@'
@echo off
setlocal
cd /d "%~dp0..\.."
for /f "usebackq tokens=*" %%I in (`"%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VSROOT=%%I"
if not defined VSROOT exit /b 1
call "%VSROOT%\VC\Auxiliary\Build\vcvars64.bat" || exit /b 1
set "PATH=%CD%\.build\compiler\bin;%CD%\.build\llvm-mingw-20261215-ucrt-x86_64\bin;%PATH%"
set "LOCALAPPDATA=%TEMP%\Veyndir-Build"
cd /d "%~dp0"
blood build veyndir.main -o no-c.exe --release --opt s
exit /b %errorlevel%
'@
Set-Content "$work/probe.cmd" $script -Encoding ascii
& "$work/probe.cmd" *> "$work/link.log"
$code=$LASTEXITCODE
$log=Get-Content "$work/link.log" -Raw
$missing=@([regex]::Matches($log,'undefined symbol: (lx_\w+)') | ForEach-Object {$_.Groups[1].Value} | Sort-Object -Unique)
if($code -and !$missing.Count){throw "Inspect $work/link.log"}
$missing | Set-Content "$work/missing.txt"
[pscustomobject]@{Linked=($code -eq 0);ReportedSymbols=$missing.Count;Truncated=($log -match 'too many errors emitted');Directory=$work.FullName}
if($RequirePure -and $code){throw 'The application still requires native bindings'}
