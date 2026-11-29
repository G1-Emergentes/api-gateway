$ErrorActionPreference = 'Stop'
$executable = Join-Path $PSScriptRoot 'out/build/x64-debug/mirage-api-gateway.exe'
if (-not (Test-Path -LiteralPath $executable)) {
    throw 'Build the gateway with the x64-debug preset. See api-gateway/README.md.'
}
Push-Location $PSScriptRoot
try {
    & $executable
    exit $LASTEXITCODE
} finally {
    Pop-Location
}
