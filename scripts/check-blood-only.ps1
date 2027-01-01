# A second, isolated link from Blood sources, manifest and Windows resources.
# -RequirePure remains available to callers of the old diagnostic.
param([switch]$RequirePure)
$ErrorActionPreference='Stop'
Push-Location "$PSScriptRoot/.."
try {
    if (Get-ChildItem src,tests,scripts -Recurse -File -Include *.c,*.h,*.cpp,*.asm,*.obj,*.lib) {
        throw 'Unexpected native sources or object files'
    }
    if (Test-Path native) {
        if (Get-ChildItem native -Recurse -File) { throw 'Review files in native/' }
    }
    & ./scripts/locales.ps1
    & ./scripts/test-storage.cmd pure
    if ($LASTEXITCODE) { throw 'Isolated Blood build failed' }
} finally { Pop-Location }
