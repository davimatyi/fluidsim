param(
    [ValidateSet("Debug", "Release")]
    [string]$Config = "Release"
)

$ErrorActionPreference = "Stop"

$candidates = @(
    (Join-Path $PSScriptRoot "build\fluidsim.exe"),
    (Join-Path $PSScriptRoot "build\$Config\fluidsim.exe")
)

$exe = $candidates | Where-Object { Test-Path $_ } | Select-Object -First 1
if (-not $exe) {
    & (Join-Path $PSScriptRoot "build.ps1") -Config $Config
    if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
    $exe = $candidates | Where-Object { Test-Path $_ } | Select-Object -First 1
}

if (-not $exe) {
    throw "fluidsim.exe not found after build."
}

& $exe
