$ErrorActionPreference='Stop'
Set-Location "$PSScriptRoot/.."
$d="$pwd/.build/probe"
New-Item $d -ItemType Directory -Force | Out-Null
Copy-Item *.h,*.ico,package.blood,veyndir.manifest,src,build.cmd $d -Recurse -Force
Copy-Item scripts/scan-probe.h "$d/shots.h" -Force
(Get-Content native.c -Raw).Replace('flags = options & 3;', 'flags = GetEnvironmentVariableW(L"SCAN_OFF",NULL,0)?1:3;').Replace('win, 4, 50','win, 4, 10')|Set-Content "$d/native.c"
(Get-Content build.cmd -Raw).Replace('%CD%\.build\',"$pwd\.build\")|Set-Content "$d/build.cmd" -Encoding ascii
Set-Location $d
./build.cmd shots
if($LASTEXITCODE){throw 'build'}
'Enabled,Phase,WallMs,CpuMs,PeakPrivate,PeakWS,Private,WS,Bytes'|Set-Content scan.csv -Encoding ascii
$dir=[IO.Directory]::CreateTempSubdirectory("VeyndirScan-").FullName
try {
 $data=[byte[]]::new(64)
 foreach($i in 1..20){foreach($j in 1..25){$null=[IO.Directory]::CreateDirectory("$dir/$i/$j");foreach($k in 1..40){[IO.File]::WriteAllBytes("$dir/$i/$j/$k.dat",$data)}}}
 foreach($n in 0,1,1,0,0,1,1,0){
    $env:SCAN_OFF=if(!$n){'1'}else{$null}
    $p=Start-Process "$pwd\Veyndir-Shots.exe" -WindowStyle Hidden -WorkingDirectory $pwd -ArgumentList ('"'+$dir+'"') -PassThru
    if(!$p.WaitForExit(45000)){throw "timeout"}
 }
 Get-Content scan.csv
}finally{
 foreach($i in 1..20){foreach($j in 1..25){foreach($k in 1..40){[IO.File]::Delete("$dir/$i/$j/$k.dat")};[IO.Directory]::Delete("$dir/$i/$j")};[IO.Directory]::Delete("$dir/$i")};[IO.Directory]::Delete($dir)
}
