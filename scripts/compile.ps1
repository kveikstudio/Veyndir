# Run inside the x64 tools environment prepared by build.cmd.
param([string]$Output='Veyndir.exe')
$ErrorActionPreference='Stop'
if ((Get-Content package.blood -Raw) -match 'c_sources|lib_dirs|archives:') { throw 'Unexpected additional native inputs' }
if (Get-ChildItem src -Recurse -File | Where-Object Extension -ne '.blood') { throw 'Only Blood sources belong under src' }
& "$PSScriptRoot/roots.ps1" -Source (Resolve-Path src).Path
# Windows obtains callback addresses from the EXE export table. Export only
# registered callbacks, never the whole set of internal FFI entry points.
$code=(Get-Content src/*.blood -Exclude roots_generated.blood,locales_generated.blood) -join "`n"
$callbacks=[regex]::Matches($code,'\bcb\(b"(lx_\w+)\\0"\)') |
    ForEach-Object {$_.Groups[1].Value} | Sort-Object -Unique
if ('lx_arena_def' -notin $callbacks -or 'lx_win_main' -notin $callbacks) { throw 'Missing window callbacks' }
$previous=$env:LINK
try {
    $env:LINK=($callbacks | ForEach-Object { "/EXPORT:$_" }) -join ' '
    & blood build veyndir.main -o $Output --release --opt s --offline
    if ($LASTEXITCODE) { throw 'Blood link failed' }
    & mt.exe -nologo -manifest assets/veyndir.manifest "-outputresource:$Output;1"
    if ($LASTEXITCODE) { throw 'Manifest failed' }
    $pe=(& llvm-objdump.exe -p $Output) -join "`n"
    if ($LASTEXITCODE) { throw 'Cannot inspect EXE' }
    foreach ($symbol in $callbacks) {
        if ($pe -notmatch ("\b"+$symbol+"\b")) { throw "Missing callback $symbol" }
    }
    "Verified $($callbacks.Count) Blood callbacks"
} finally { $env:LINK=$previous }
