param(
    [ValidateSet("Release", "Debug")][string]$Config = "Release",
    [switch]$Static,
    [int]$Jobs = 0,
    [string]$InstallPrefix = ""
)

$ErrorActionPreference = "Stop"
$root = Split-Path -Parent $PSScriptRoot
$src = Join-Path $root "imported\qt"

if (-not (Test-Path (Join-Path $src "CMakeLists.txt"))) {
    Write-Host "imported\qt is empty. Run: git submodule update --init --depth 1" -ForegroundColor Yellow
    exit 1
}
if (-not $InstallPrefix) {
    $InstallPrefix = Join-Path $root "imported\qt-install"
}
if ($Jobs -le 0) {
    $Jobs = [Environment]::ProcessorCount
}
$buildDir = Join-Path $root "imported\qt-build"

Write-Host "Qt source : $src"
Write-Host "Qt install: $InstallPrefix"
Write-Host "Static    : $Static"
Write-Host "Jobs      : $Jobs"

$cmakeArgs = @(
    "-S", $src, "-B", $buildDir,
    "-DCMAKE_INSTALL_PREFIX=$InstallPrefix",
    "-DQT_BUILD_EXAMPLES=OFF",
    "-DQT_BUILD_TESTS=OFF",
    "-DQT_BUILD_EXAMPLES_BY_DEFAULT=OFF",
    "-DQT_BUILD_TESTS_BY_DEFAULT=OFF",
    "-DFEATURE_sql=OFF",
    "-DFEATURE_testlib=OFF"
)
if ($Static) {
    $cmakeArgs += @("-DBUILD_SHARED_LIBS=OFF", "-DFEATURE_static=ON")
}

& cmake @cmakeArgs
if ($LASTEXITCODE -ne 0) { throw "configure failed" }

& cmake --build $buildDir --config $Config --parallel $Jobs
if ($LASTEXITCODE -ne 0) { throw "build failed" }

& cmake --install $buildDir --config $Config
if ($LASTEXITCODE -ne 0) { throw "install failed" }

Write-Host "Qt installed to $InstallPrefix" -ForegroundColor Green
