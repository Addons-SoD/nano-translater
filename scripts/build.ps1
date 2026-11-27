param(
    [string]$QtPrefix = "",
    [ValidateSet("Release", "Debug", "RelWithDebInfo")][string]$Config = "Release",
    [switch]$Deploy,
    [switch]$Clean
)

$ErrorActionPreference = "Stop"
$root = Split-Path -Parent $PSScriptRoot
$buildDir = Join-Path $root "build"
$appName = "NanoTranslator"

if ($Clean -and (Test-Path $buildDir)) {
    Remove-Item -Recurse -Force $buildDir
}

# 1) find a Qt tree: -QtPrefix > imported\qt-install > $env:QTDIR
if (-not $QtPrefix) {
    $vendored = Join-Path $root "imported\qt-install"
    if (Test-Path (Join-Path $vendored "lib\cmake\Qt6\Qt6Config.cmake")) {
        $QtPrefix = $vendored
    }
}
if (-not $QtPrefix -and $env:QTDIR) {
    if (Test-Path (Join-Path $env:QTDIR "lib\cmake\Qt6\Qt6Config.cmake")) {
        $QtPrefix = $env:QTDIR
    }
}
if (-not $QtPrefix) {
    Write-Host "Qt not found." -ForegroundColor Yellow
    Write-Host "  - pass a Qt kit:  .\scripts\build.ps1 -QtPrefix C:\Qt\6.8.0\msvc2022_64"
    Write-Host "  - or build the vendored source first:  .\scripts\build_qt.ps1"
    exit 1
}
Write-Host "Qt prefix : $QtPrefix"

# 2) configure + build
& cmake -S $root -B $buildDir "-DCMAKE_PREFIX_PATH=$QtPrefix"
if ($LASTEXITCODE -ne 0) { throw "cmake configure failed" }

& cmake --build $buildDir --config $Config --parallel
if ($LASTEXITCODE -ne 0) { throw "cmake build failed" }

$exe = Get-ChildItem -Path $buildDir -Recurse -Filter "$appName.exe" |
    Where-Object { $_.FullName -notmatch "\\CMakeFiles\\" } |
    Sort-Object LastWriteTime -Descending |
    Select-Object -First 1
if (-not $exe) { throw "$appName.exe not produced" }
Write-Host "built    : $($exe.FullName)" -ForegroundColor Green

# 3) optional: collect runtime next to the exe
if ($Deploy) {
    $windeployqt = Join-Path $QtPrefix "bin\windeployqt.exe"
    if (-not (Test-Path $windeployqt)) { throw "windeployqt not found: $windeployqt" }

    $dist = Join-Path $root "dist"
    if (Test-Path $dist) { Remove-Item -Recurse -Force $dist }
    New-Item -ItemType Directory -Force -Path $dist | Out-Null
    Copy-Item $exe.FullName $dist

    $deployArgs = @("--no-translations", "--no-opengl-sw", "--no-system-d3d-compiler", "--no-compiler-runtime")
    if ($Config -eq "Release") { $deployArgs += "--release" } else { $deployArgs += "--debug" }
    & $windeployqt @deployArgs (Join-Path $dist "$appName.exe")
    if ($LASTEXITCODE -ne 0) { throw "windeployqt failed" }
    Write-Host "deployed : $dist" -ForegroundColor Green
}
