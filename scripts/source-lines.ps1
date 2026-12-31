#requires -Version 7.3
# Count production code in the working tree, including C headers.
# Use the repository manifest to exclude generated locale tables.
$ErrorActionPreference='Stop'
$root=(Resolve-Path "$PSScriptRoot/..").Path
$files=git -C $root ls-files -- 'src/*.blood' 'native/*.c' 'native/*.h'
if($LASTEXITCODE -or !$files){throw 'Run in a Veyndir Git checkout'}
$comments=[regex]::new('"(?:\\.|[^"\\])*"|''(?:\\.|[^''\\])*''|//[^\n]*|/\*[\s\S]*?\*/')
$counts=@{Blood=0;C=0}
foreach($file in $files){
    if($file -eq 'native/shots.h' -or $file.EndsWith('_tests.blood')){continue}
    $source=[IO.File]::ReadAllText((Join-Path $root $file)).Replace([string][char]13,'')
    $language=if($file.EndsWith('.blood')){'Blood'}else{'C'}
    if($language -eq 'Blood'){
        $source=($source -csplit '\ntest "',2)[0]
    }
    $code=$comments.Replace($source,[System.Text.RegularExpressions.MatchEvaluator]{
        param($hit)
        if($hit.Value.StartsWith('/')){return ''}
        return $hit.Value
    })
    $counts[$language]+=([regex]::Matches($code,'(?m)^[^\n]*\S[^\n]*$')).Count
}
[pscustomobject]@{
    Blood=$counts.Blood
    C=$counts.C
    BloodPercent=[math]::Round(100*$counts.Blood/($counts.Blood+$counts.C),1)
}
