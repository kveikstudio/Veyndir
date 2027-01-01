#requires -Version 7.2
param([switch]$SkipBuild)
$ErrorActionPreference='Stop'
$root=(Resolve-Path "$PSScriptRoot/..").Path
if (!$SkipBuild) {
    Push-Location $root
    try { & "$root/scripts/build.ps1" -Shots } finally { Pop-Location }
}
$exe=(Resolve-Path "$root/Veyndir-Shots.exe").Path
$d=[IO.Directory]::CreateDirectory("$root/.build/probe").FullName
$csv="$d/scan.csv"
'Enabled,Phase,WallMs,CpuMs,PeakPrivate,PeakWS,Private,WS,Bytes' | Set-Content $csv -Encoding ascii
$dir=[IO.Directory]::CreateTempSubdirectory("VeyndirScan-").FullName
try {
    $data=[byte[]]::new(64)
    foreach ($i in 1..20) {
        foreach ($j in 1..25) {
            $null=[IO.Directory]::CreateDirectory("$dir/$i/$j")
            foreach ($k in 1..40) { [IO.File]::WriteAllBytes("$dir/$i/$j/$k.dat",$data) }
        }
    }
    foreach ($n in 0,1,1,0,0,1,1,0) {
        $info=[Diagnostics.ProcessStartInfo]::new($exe)
        $info.WorkingDirectory=$d
        $info.UseShellExecute=$false
        $info.WindowStyle='Hidden'
        $info.ArgumentList.Add($dir)
        $info.Environment['VEYNDIR_SCAN']=[string]$n
        $info.Environment['LOCALAPPDATA']=$d
        $info.Environment['APPDATA']=$d
        $p=[Diagnostics.Process]::Start($info)
        try {
            if (!$p.WaitForExit(45000)) { $p.Kill(); $p.WaitForExit(); throw 'Scan timeout' }
            if ($p.ExitCode -ne 0) { throw "Scan failed with exit code $($p.ExitCode)" }
        } finally { $p.Dispose() }
        $rows=@(Import-Csv $csv | Select-Object -Last 3)
        if ($rows.Count -ne 3 -or ($rows.Phase -join ',') -ne '0,1,2') { throw 'Incomplete sample' }
        foreach ($row in $rows) {
            if ([int]$row.Enabled -ne $n -or [long]$row.Bytes -ne $n*1280000) { throw 'Unexpected scan total' }
        }
    }
    if (@(Import-Csv $csv).Count -ne 24) { throw 'Incomplete run' }
    Get-Content $csv
} finally {
    foreach ($i in 1..20) {
        foreach ($j in 1..25) {
            if (![IO.Directory]::Exists("$dir/$i/$j")) { continue }
            foreach ($k in 1..40) { [IO.File]::Delete("$dir/$i/$j/$k.dat") }
            [IO.Directory]::Delete("$dir/$i/$j")
        }
        if ([IO.Directory]::Exists("$dir/$i")) { [IO.Directory]::Delete("$dir/$i") }
    }
    [IO.Directory]::Delete($dir)
}
