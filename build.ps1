param(
    [ValidateSet("Debug", "Release")]
    [string]$Config = "Release"
)

$ErrorActionPreference = "Stop"

$vsRoot = "C:\Program Files (x86)\Microsoft Visual Studio\2019\BuildTools"
$vcvars = Join-Path $vsRoot "VC\Auxiliary\Build\vcvars64.bat"
$vsCmakeDir = Join-Path $vsRoot "Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin"
$vsNinjaDir = Join-Path $vsRoot "Common7\IDE\CommonExtensions\Microsoft\CMake\Ninja"

if (Test-Path $vsCmakeDir) {
    $env:PATH = "$vsCmakeDir;$vsNinjaDir;$env:PATH"
}

$cmakeCmd = Get-Command cmake -ErrorAction SilentlyContinue
if (-not $cmakeCmd) {
    throw "CMake executable not found. Please install CMake or Visual Studio Build Tools."
}

$buildDir = Join-Path $PSScriptRoot "build"
$needsConfigure = -not (Test-Path (Join-Path $buildDir "CMakeCache.txt"))

$ninjaCmd = Get-Command ninja -ErrorAction SilentlyContinue
if ($ninjaCmd -and (Test-Path $vcvars)) {
    $configurePart = ""
    if ($needsConfigure) {
        $configurePart = "cmake -S `"$PSScriptRoot`" -B `"$buildDir`" -G Ninja -DCMAKE_BUILD_TYPE=$Config && "
    }
    $cmdLine = "`"$vcvars`" && ${configurePart}cmake --build `"$buildDir`""
    cmd /c $cmdLine
    if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
} else {
    if ($needsConfigure) {
        cmake -S $PSScriptRoot -B $buildDir -G "Visual Studio 16 2019" -A x64
        if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
    }
    cmake --build $buildDir --config $Config
    if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
}

Write-Host "Build succeeded ($Config)."
