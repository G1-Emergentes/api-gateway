param([string]$Path = (Join-Path $PSScriptRoot '.env'))

$settings = @{}
if (Test-Path -LiteralPath $Path) {
    $lineNumber = 0
    foreach ($line in Get-Content -LiteralPath $Path -Encoding UTF8 -ErrorAction Stop) {
        $lineNumber++
        $entry = $line.Trim()
        if (!$entry -or $entry.StartsWith('#')) { continue }
        if ($entry -cnotmatch '^(GATEWAY_[A-Z0-9_]+)\s*=\s*(.*)$') {
            throw ('Invalid gateway setting at {0}:{1}. Use GATEWAY_NAME=value.' -f $Path, $lineNumber)
        }
        $settings[$Matches[1]] = $Matches[2] -creplace '^([''"])(.*)\1$', '$2'
    }
}

foreach ($variable in Get-ChildItem Env:GATEWAY_*) {
    if ($variable.Value) { $settings[$variable.Name] = $variable.Value }
}
return $settings
