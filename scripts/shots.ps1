# Instrument a disposable source copy only. The normal executable has no test timer.
param([Parameter(Mandatory)][string]$Root)
$ErrorActionPreference='Stop'
$rootPath=(Resolve-Path $Root).Path
if ($rootPath -eq (Resolve-Path "$PSScriptRoot/..").Path) { throw 'Use a separate build directory' }
function Set-ProbeHook([string]$File,[string]$Pattern,[string]$Replacement) {
    $source=Get-Content $File -Raw
    if ([regex]::Matches($source,$Pattern).Count -ne 1) { throw "Probe hook mismatch in $File" }
    Set-Content $File ($source -replace $Pattern,$Replacement) -NoNewline -Encoding utf8NoBOM
}
Set-ProbeHook "$Root/src/port_boot.blood" 'boot_probe\(\) -> i32 \{\s*g_bench\(\)\s*\}' 'boot_probe() -> i32 { shot_start() }'
Set-ProbeHook "$Root/src/port_main.blood" 'bridge_main_diagnostics\(\) \{\s*\}' 'bridge_main_diagnostics() { shot_tick() }'
Set-ProbeHook "$Root/src/port_list.blood" 'set_flags\(options & 3\)' 'set_flags(shot_flags(options))'
$probe="$PSScriptRoot/../tests/shots/shots.blood"
Copy-Item $probe "$Root/src/shots.blood" -Force
$symbols=[regex]::Matches((Get-Content $probe -Raw),'= "([a-zA-Z0-9_]+)"') | ForEach-Object {$_.Groups[1].Value} | Sort-Object -Unique
$manifest=Get-Content "$Root/package.blood" -Raw
$new=$symbols | Where-Object { !$manifest.Contains('"' + $_ + '"') } | ForEach-Object { '"'+$_+'",' }
Set-ProbeHook "$Root/package.blood" 'symbols:\s*\[' ('symbols: ['+($new -join ' '))
