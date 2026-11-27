param(
    [ValidateSet("Release", "Debug")][string]$Config = "Release",
    [switch]$Static,
    [int]$Jobs = 0,
    [string]$InstallPrefix = "",
    [string]$VcVars = "",
    [switch]$Fresh
)

# Builds Qt from the vendored sources in imported\qt.
#
# Qt's build system toggles EXCLUDE_FROM_ALL per configuration, which the
# "Visual Studio" generators reject, so this script uses Ninja (the upstream
# recommended generator) and runs everything inside a vcvars64 environment.

$ErrorActionPreference = "Stop"
$root = Split-Path -Parent $PSScriptRoot
$src = Join-Path $root "imported\qt"
$buildDir = Join-Path $root "imported\qt-build"

if (-not (Test-Path (Join-Path $src "CMakeLists.txt"))) {
    Write-Host "imported\qt has no sources." -ForegroundColor Yellow
    Write-Host "  - git submodule update --init --depth 1   (needs access to github.com)"
    Write-Host "  - or .\scripts\fetch_qt_source.ps1        (downloads the official source package)"
    exit 1
}

if (-not $InstallPrefix) {
    $InstallPrefix = Join-Path $root "imported\qt-install"
}
if ($Jobs -le 0) {
    $Jobs = [Environment]::ProcessorCount
}

# 1) locate vcvars64.bat
if (-not $VcVars) {
    $candidates = @(
        "C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat",
        "C:\Program Files\Microsoft Visual Studio\2022\Professional\VC\Auxiliary\Build\vcvars64.bat",
        "C:\Program Files\Microsoft Visual Studio\2022\Enterprise\VC\Auxiliary\Build\vcvars64.bat",
        "C:\Program Files\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat",
        "C:\Program Files (x86)\Microsoft Visual Studio\2019\BuildTools\VC\Auxiliary\Build\vcvars64.bat"
    )
    foreach ($c in $candidates) {
        if (Test-Path $c) { $VcVars = $c; break }
    }
}
if (-not $VcVars -or -not (Test-Path $VcVars)) {
    Write-Host "vcvars64.bat not found. Pass -VcVars <path>." -ForegroundColor Yellow
    exit 1
}

# 2) locate ninja (PATH first, then the pip-installed copy)
$ninjaExe = (Get-Command ninja -ErrorAction SilentlyContinue).Source
if (-not $ninjaExe) {
    try {
        $pyDir = & python -c "import ninja;print(ninja.BIN_DIR)" 2>$null
        if ($pyDir) {
            $pyDir = "$pyDir".Trim()
            if (Test-Path (Join-Path $pyDir "ninja.exe")) { $ninjaExe = Join-Path $pyDir "ninja.exe" }
        }
    } catch {}
}
$ninjaDir = if ($ninjaExe) { Split-Path -Parent $ninjaExe } else { "" }
if (-not $ninjaDir) {
    Write-Host "ninja not found. Install it with:  python -m pip install ninja" -ForegroundColor Yellow
    exit 1
}

# 3) perl is needed by Qt's syncqt when building from source
$perlDir = ""
foreach ($p in @("C:\Program Files\Git\usr\bin\perl.exe", "C:\Strawberry\perl\bin\perl.exe")) {
    if (Test-Path $p) { $perlDir = Split-Path -Parent $p; break }
}

if ($Fresh -and (Test-Path $buildDir)) {
    Remove-Item $buildDir -Recurse -Force
}

$staticArgs = if ($Static) { "-DBUILD_SHARED_LIBS=OFF" } else { "-DBUILD_SHARED_LIBS=ON" }

$bat = Join-Path $env:TEMP "nano_translator_build_qt.bat"
$lines = @(
    "@echo off",
    "setlocal",
    "call `"$VcVars`" >nul",
    "set `"PATH=$ninjaDir;$(if ($perlDir) { $perlDir + ';' } else { '' })%PATH%`"",
    "cd /d `"$root`"",
    "cmake -S `"$src`" -B `"$buildDir`" -G Ninja " +
        "-DCMAKE_BUILD_TYPE=$Config " +
        "-DCMAKE_INSTALL_PREFIX=`"$InstallPrefix`" " +
        "$staticArgs " +
        "-DQT_BUILD_EXAMPLES=OFF -DQT_BUILD_TESTS=OFF " +
        "-DQT_BUILD_EXAMPLES_BY_DEFAULT=OFF -DQT_BUILD_TESTS_BY_DEFAULT=OFF " +
        "-DFEATURE_sql=OFF -DFEATURE_testlib=OFF " +
        "-DCMAKE_POLICY_VERSION_MINIMUM=3.5",
    "if errorlevel 1 exit /b 1",
    "cmake --build `"$buildDir`" --parallel $Jobs",
    "if errorlevel 1 exit /b 1",
    "cmake --install `"$buildDir`"",
    "if errorlevel 1 exit /b 1",
    "echo QT_BUILD_OK"
)
$lines | Set-Content -Path $bat -Encoding ASCII

Write-Host "Qt source : $src"
Write-Host "Qt build  : $buildDir"
Write-Host "Qt install: $InstallPrefix"
Write-Host "Static    : $Static"
Write-Host "Jobs      : $Jobs"
Write-Host "vcvars    : $VcVars"
Write-Host "ninja     : $ninjaDir"
Write-Host ""
Write-Host "building Qt from source, this takes a while..." -ForegroundColor Cyan

& cmd /c $bat
if ($LASTEXITCODE -ne 0) { throw "Qt build failed" }

Write-Host "Qt installed to $InstallPrefix" -ForegroundColor Green
