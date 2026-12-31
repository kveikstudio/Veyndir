# Generate immutable UTF-16 tables. No runtime file loading or editable printf formats.
$codes = 'de','en','es','fr','it','pt','zh','ja'
$format = '%(?:%|[-\d.]*[a-zA-Z])|\\[nrt\\]'
$tables = foreach ($code in $codes) {
    $values = @{}
    $sources = @("$PSScriptRoot/../locales/$code.txt")
    foreach ($dir in Get-ChildItem "$PSScriptRoot/../locales" -Directory) {
        $sources += Join-Path $dir.FullName "$code.txt"
    }
    foreach ($row in Get-Content -LiteralPath $sources -Encoding utf8) {
        if (!$row.Length) { continue }
        if ($row -notmatch '^(\d+)\|(.+)$') { throw "Invalid row in $code $row" }
        $id = [int]$Matches[1]
        $value = $Matches[2]
        if ($values.ContainsKey($id) -or $value -match '"|\\(?![nrt\\])(?<!\\\\)') { throw "Invalid $code $id" }
        $values[$id] = $value
    }
    if ($code -eq 'de') { $base = $values }
    if ($values.Count -ne $base.Count) { throw "Wrong message count in $code" }
    foreach ($id in $base.Keys) {
        if (!$values.ContainsKey($id) -or ([regex]::Matches($values[$id],$format).Value -join '|') -cne ([regex]::Matches($base[$id],$format).Value -join '|')) { throw "Format mismatch $code $id" }
    }
    $entries = foreach ($id in ($base.Keys | Sort-Object)) { '    ['+$id+'] = L"'+$values[$id]+'",' }
    "{`n"+($entries -join "`n")+"`n},"
}
$sources = Get-ChildItem "$PSScriptRoot/../native","$PSScriptRoot/../tests" -File -Recurse | Where-Object { $_.Extension -in '.h','.c' -and $_.Name -ne 'locales.generated.h' }
foreach ($source in $sources) {
    $text = [IO.File]::ReadAllText($source.FullName)
    foreach ($match in [regex]::Matches($text,'\bUI\((\d+)\)')) {
        $id=[int]$match.Groups[1].Value
        if (!$base.ContainsKey($id)) { throw "Missing UI($id) in $($source.Name)" }
    }
}
$size = 1 + ($base.Keys | Measure-Object -Maximum).Maximum
@(
    'static const WCHAR *const localeCodes[] = {L"'+($codes -join '",L"')+'"};'
    "static const WCHAR *const messages[][$size] = {"
    $tables
    '};'
) | Set-Content "$PSScriptRoot/../native/locales.generated.h" -Encoding utf8
