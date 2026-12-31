#requires -Version 7.2
param([switch]$Shots, [switch]$CompileOnly)
$ErrorActionPreference = 'Stop'
Set-Location "$PSScriptRoot/.."
New-Item .build -ItemType Directory -Force | Out-Null
function Get-VerifiedArchive($Name,$Url,$Hash,$Destination,$Marker) {
    $file = ".build/$Name.zip"
    if (!(Test-Path $file)) { Invoke-WebRequest $Url -OutFile $file -MaximumRetryCount 2 }
    if ((Get-FileHash $file).Hash -ne $Hash) { throw "Checksum mismatch for $file" }
    if (!(Test-Path ".build/$Marker")) {
        New-Item ".build/$Destination" -ItemType Directory -Force | Out-Null
        tar.exe -xf $file -C ".build/$Destination"
        if ($LASTEXITCODE) { throw "Cannot extract $Name" }
    }
}
Get-VerifiedArchive compiler 'https://github.com/anomalyco/blood/releases/download/v0.0.28/blood-0.0.28-windows-x86_64.zip' '096ab95093b94792736121437f43f5eed7a240d14030196c126db79dd1f6aa0b' compiler compiler/bin/blood.exe
$llvm = 'llvm-mingw-20261215-ucrt-x86_64'
Get-VerifiedArchive llvm "https://github.com/mstorsjo/llvm-mingw/releases/download/20261215/$llvm.zip" '3a8a99a53ba23f48e8f9c41214e3170a97aeb1b0b7d9dd2eb4e2c514669a2797' . "$llvm/bin/clang.exe"
Copy-Item ".build/$llvm/bin/ld.lld.exe" ".build/$llvm/bin/lld-link.exe" -Force
$hash = '29273ae076bcbbf5a9d82dd2301fdd87c18a39e2429a71e727b3a8647c03f4d2'
Get-VerifiedArchive bgrep "https://anoma.ly/release/bgrep/files/$hash/bgrep-0.1.9-windows-x64.zip" $hash bgrep bgrep/bgrep.exe
$tool = (Get-ChildItem .build/bgrep -Filter bgrep.exe -Recurse | Select-Object -First 1).FullName
if ((Get-FileHash $tool).Hash -ne 'F5DD37D1C3601B61795E2A893F1AFC305F95704CB451CDFB28E019FB2210B777') { throw 'Unexpected bgrep binary' }
& ./scripts/locales.ps1
$buildLog = if ($Shots) { & ./scripts/build.cmd shots 2>&1 } else { & ./scripts/build.cmd 2>&1 }
$buildLog | ForEach-Object { Write-Host $_ }
if ($buildLog -match 'error:|error C[0-9]+|fatal error') { throw 'Compiler error' }
if ($LASTEXITCODE) { throw 'Build or tests failed' }
if ($Shots -or $CompileOnly) { return }
if ((Get-AuthenticodeSignature Veyndir.exe).Status -ne 'NotSigned') { throw 'Expected an unsigned executable' }
$version = [regex]::Match((Get-Content package.blood -Raw),'version: "([\d.]+)"').Groups[1].Value
$stage = ".build/pack-$([guid]::NewGuid())"
New-Item "$stage/licenses/Blood","$stage/tools",dist -ItemType Directory -Force | Out-Null
Copy-Item Veyndir.exe,docs/Veyndir.png,README.md,docs,metrics $stage -Recurse
Copy-Item .build/compiler/LICENSE,.build/compiler/THIRD-PARTY-NOTICES.md,.build/compiler/UNICODE-LICENSE.txt "$stage/licenses/Blood"
$dir = Split-Path $tool
Copy-Item $tool,"$dir/LICENSE","$dir/UNICODE-LICENSE.txt","$dir/README.md" "$stage/tools"
$name = "Veyndir-$version-windows-x64-unsigned.zip"
Compress-Archive "$stage/*" "dist/$name" -Force
"$((Get-FileHash "dist/$name").Hash.ToLowerInvariant())  $name" | Tee-Object -FilePath "dist/$name.sha256"
