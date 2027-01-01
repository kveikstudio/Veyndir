#requires -Version 7.3
# Count tracked application sources, including C headers and ABI checks.
# -Revision reads a Git snapshot, leaving the working tree unchanged.
param([string]$Revision)
$ErrorActionPreference='Stop'
$root=(Resolve-Path "$PSScriptRoot/..").Path
$archive=$null
$imports=[Collections.Generic.HashSet[string]]::new()
$exports=[Collections.Generic.HashSet[string]]::new()
$comments=[regex]::new('"(?:\\.|[^"\\])*"|''(?:\\.|[^''\\])*''|//[^\n]*|/\*[\s\S]*?\*/')
$counts=@{Blood=0;C=0}
try{
    if($Revision){
        $sha=git -C $root rev-parse --verify --end-of-options "$Revision^{commit}"
        if($LASTEXITCODE){throw 'Unknown revision'}
        $dir=New-Item -ItemType Directory -Force "$root/.build"
        $snapshot=Join-Path $dir "source-$sha.zip"
        $paths=@(git -C $root ls-tree --name-only $sha -- src native)
        git -C $root archive --format=zip --output=$snapshot $sha -- $paths
        if($LASTEXITCODE){throw 'Could not archive source'}
        $archive=[IO.Compression.ZipFile]::OpenRead($snapshot)
        $files=$archive.Entries.FullName
    }else{
        $files=git -C $root ls-files -- src native
        if($LASTEXITCODE -or !$files){throw 'Run in a Veyndir Git checkout'}
    }
    foreach($file in $files){
        if($file -notmatch '^(src/.+\.blood|native/.+\.[ch])$' -or
           $file -in 'native/shots.h','native/locales.generated.h' -or $file.EndsWith('_tests.blood')){continue}
        if($archive){
            $reader=[IO.StreamReader]::new($archive.GetEntry($file).Open())
            try{$source=$reader.ReadToEnd()}finally{$reader.Dispose()}
        }else{$source=[IO.File]::ReadAllText((Join-Path $root $file))}
        $source=$source.Replace([string][char]13,'')
        $language=if($file.EndsWith('.blood')){'Blood'}else{'C'}
        if($language -eq 'Blood'){
            # A top-level test ends at its own unindented brace. Later
            # functions in the same file are still part of the application.
            $source=$source -creplace '(?ms)^test "[^\n]*\{\s*.*?^\}[ \t]*$', ''
            if($source -cmatch '(?m)^test "'){throw "Check test block format in $file"}
            foreach($m in [regex]::Matches($source,'=\s*"(lx_\w+)"')){$null=$imports.Add($m.Groups[1].Value)}
            foreach($m in [regex]::Matches($source,'@(?:export|c_fn)\("(lx_\w+)"')){$null=$exports.Add($m.Groups[1].Value)}
        }
        $code=$comments.Replace($source,[System.Text.RegularExpressions.MatchEvaluator]{
            param($hit)
            if($hit.Value.StartsWith('/')){return ''}
            return $hit.Value
        })
        $counts[$language]+=([regex]::Matches($code,'(?m)^[^\n]*\S[^\n]*$')).Count
    }
}finally{if($archive){$archive.Dispose()}}
$imports.ExceptWith($exports)
[pscustomobject]@{
    Blood=$counts.Blood
    C=$counts.C
    BloodPercent=[math]::Round(100*$counts.Blood/($counts.Blood+$counts.C),1)
    NativeImports=$imports.Count
}
