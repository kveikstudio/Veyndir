# Generate immutable UTF-16 tables. No runtime file loading or editable printf formats.
$codes = 'de','en','es','fr','it','pt','zh','ja'
$format = '%(?:%|[-\d.]*[a-zA-Z])|\\[nrt\\]'
$tables = foreach ($code in $codes) {
    $values = @{}
    foreach ($row in Get-Content "$PSScriptRoot/../locales/$code.txt" -Encoding utf8) {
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
$size = 1 + ($base.Keys | Measure-Object -Maximum).Maximum
@(
    'static const WCHAR *const localeCodes[] = {L"'+($codes -join '",L"')+'"};'
    "static const WCHAR *const messages[][$size] = {"
    $tables
    '};'
) | Set-Content "$PSScriptRoot/../locales.generated.h" -Encoding utf8
