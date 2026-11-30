param([string]$EnvFile = (Join-Path $PSScriptRoot '.env'))

$ErrorActionPreference = 'Stop'
$executable = Join-Path $PSScriptRoot 'out/build/x64-debug/mirage-api-gateway.exe'
if (-not (Test-Path -LiteralPath $executable)) {
    throw 'Build the gateway with the x64-debug preset. See api-gateway/README.md.'
}
if ($PSBoundParameters.ContainsKey('EnvFile') -and -not (Test-Path -LiteralPath $EnvFile -PathType Leaf)) {
    throw "Gateway env file not found: $EnvFile"
}
$settings = & (Join-Path $PSScriptRoot 'Read-GatewayEnvironment.ps1') -Path $EnvFile
$previousValues = @{}
Push-Location $PSScriptRoot
try {
    foreach ($name in $settings.Keys) {
        $previous = [Environment]::GetEnvironmentVariable($name, 'Process')
        if ($previous -cne $settings[$name]) {
            $previousValues[$name] = $previous
            [Environment]::SetEnvironmentVariable($name, $settings[$name], 'Process')
        }
    }
    & $executable
    exit $LASTEXITCODE
} finally {
    foreach ($name in $previousValues.Keys) {
        [Environment]::SetEnvironmentVariable($name, $previousValues[$name], 'Process')
    }
    Pop-Location
}
