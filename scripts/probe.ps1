# Run via test-storage.cmd after build.ps1 has prepared the toolchain.
param([ValidateSet('storage','session','video','pure')][string]$Mode='storage',[string]$Video)
$ErrorActionPreference='Stop'
Set-Location "$PSScriptRoot/.."
$dir=New-Item -ItemType Directory -Path ".build/check-$([guid]::NewGuid())"
Copy-Item src,assets,package.blood -Destination $dir -Recurse
function Write-Source($file,$value) { [IO.File]::WriteAllText("$dir/src/$file.blood",$value) }
if ($Mode -eq 'session') {
    Write-Source port_tags ((Get-Content src/port_tags.blood -Raw).Replace('const PORT_SESSION_MODE: i32 = 1','const PORT_SESSION_MODE: i32 = 2'))
} elseif ($Mode -ne 'pure') {
    if ($Mode -eq 'video') { Copy-Item -LiteralPath $Video -Destination "$dir/sample.mp4" }
    Get-ChildItem tests/storage/*.blood | ForEach-Object { Copy-Item $_.FullName "$dir/src/storage_$($_.Name)" }
    Write-Source port_undo ((Get-Content src/port_undo.blood -Raw).Replace('"lx_undo_prompt"','"lx_probe_prompt"'))
    Write-Source port_dialogs ((Get-Content src/port_dialogs.blood -Raw) -replace '(?m)^ +PortDialogs\.conflict\(plan,g_win\(\),.*$','        probe_choice()')
    $tags=(Get-Content src/port_tags.blood -Raw) -replace '(?m)^pub fn port_tag_root\(\).*$', 'pub fn port_tag_root() -> u64 { rd64(port_mem(1)+544) }'
    if ($tags.Contains('Veyndir\\Tags')) { throw 'Expected an isolated tag registry path' }
    Write-Source port_tags $tags
    $main=(Get-Content src/main.blood -Raw)
    Write-Source main ($main.Substring(0,$main.IndexOf('pub fn main()'))+'
pub fn main() -> u8 {
    keep_exports()
    if !init_state() { return 254 }
    p_languageInit()
    let win_result = storage_windows()
    if win_result != 0 { return win_result.to_u8() }
    storage_probe().to_u8()
}
')
    $package=Get-Content package.blood -Raw
    foreach($name in 'GetCurrentDirectoryW','CopyFileW','PathFileExistsW','SetFileAttributesW','OleUninitialize','PeekMessageW','GetProcessHandleCount'){
        if(!$package.Contains('"'+$name+'"')){ $package=$package.Replace('"lx_*",','"lx_*",'+[char]10+'  "'+$name+'",') }
    }
    Set-Content "$dir/package.blood" $package -NoNewline
}
"Probe directory $dir"
Push-Location $dir
try {
    & "$PSScriptRoot/compile.ps1" -Output check.exe
    if ($Mode -eq 'pure') { 'Linked using only Blood application sources'; return }
    if ($Mode -eq 'session') {
        & "$PSScriptRoot/test-session.ps1" -Exe "$dir/check.exe"
    } else {
        $p=Start-Process -FilePath "$dir/check.exe" -WorkingDirectory $dir -PassThru -WindowStyle Hidden
        if (!$p.WaitForExit(120000)) { $p.Kill(); throw 'Storage probe timed out' }
        if ($p.ExitCode -or !(Test-Path checks.passed)) { throw "Storage checks failed with code $($p.ExitCode)" }
        Get-Content checks.passed
        'Storage checks passed'
    }
} finally { Pop-Location }
