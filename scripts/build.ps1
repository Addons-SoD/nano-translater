param(
    [string]$QtPrefix = "",
    [ValidateSet("Release", "Debug", "RelWithDebInfo")][string]$Config = "Release",
    [switch]$Deploy,
    [switch]$Clean,
    [switch]$Ninja
)

$ErrorActionPreference = "Stop"
$root = Split-Path -Parent $PSScriptRoot
$appName = "NanoTranslator"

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
    Write-Host "  - or build the vendored source first:  .\scripts\build_qt.ps1 -Static"
    exit 1
}
Write-Host "Qt prefix : $QtPrefix"

# A static Qt install has no Qt6Core.dll in bin\ - it only ships .lib files.
$isStaticQt = -not (Test-Path (Join-Path $QtPrefix "bin\Qt6Core.dll"))
Write-Host "Qt kind   : $(if ($isStaticQt) { 'static (single-file exe)' } else { 'shared (needs Qt DLLs)' })"

function Find-VcVars {
    $candidates = @(
        "C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat",
        "C:\Program Files\Microsoft Visual Studio\2022\Professional\VC\Auxiliary\Build\vcvars64.bat",
        "C:\Program Files\Microsoft Visual Studio\2022\Enterprise\VC\Auxiliary\Build\vcvars64.bat",
        "C:\Program Files\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat",
        "C:\Program Files (x86)\Microsoft Visual Studio\2019\BuildTools\VC\Auxiliary\Build\vcvars64.bat"
    )
    foreach ($c in $candidates) { if (Test-Path $c) { return $c } }
    return ""
}

function Find-NinjaDir {
    $ninja = (Get-Command ninja -ErrorAction SilentlyContinue).Source
    if ($ninja) { return (Split-Path -Parent $ninja) }
    # the pip-installed ninja shim lives in the user Scripts dir
    try {
        $pyDir = & python -c "import ninja,os;print(ninja.BIN_DIR)" 2>$null
        if ($pyDir) {
            $pyDir = "$pyDir".Trim()
            if (Test-Path (Join-Path $pyDir "ninja.exe")) { return $pyDir }
        }
    } catch {}
    foreach ($p in @(
        (Join-Path $env:APPDATA "Python\Python312\Scripts"),
        (Join-Path $env:LOCALAPPDATA "Programs\Python\Python312\Scripts")
    )) {
        if (Test-Path (Join-Path $p "ninja.exe")) { return $p }
    }
    return ""
}

if ($isStaticQt -or $Ninja) {
    # Qt's own CMake cannot be configured with MSBuild, and mixing generators
    # for the app is pointless - keep everything on Ninja inside vcvars64.
    $vcvars = Find-VcVars
    if (-not $vcvars) { throw "vcvars64.bat not found" }
    $ninjaDir = Find-NinjaDir
    if (-not $ninjaDir) { throw "ninja not found, run: python -m pip install ninja" }

    $buildDir = Join-Path $root "build-static"
    if ($Clean -and (Test-Path $buildDir)) { Remove-Item $buildDir -Recurse -Force }

    $bat = Join-Path $env:TEMP "nano_translator_build_app.bat"
    $jobs = [Environment]::ProcessorCount
    $lines = @(
        "@echo off",
        "setlocal",
        "call `"$vcvars`" >nul",
        "set `"PATH=$ninjaDir;%PATH%`"",
        "cd /d `"$root`"",
        "cmake -S . -B build-static -G Ninja -DCMAKE_BUILD_TYPE=$Config -DCMAKE_PREFIX_PATH=`"$QtPrefix`"",
        "if errorlevel 1 exit /b 1",
        "cmake --build build-static --parallel $jobs",
        "echo APP_BUILD_EXIT=%ERRORLEVEL%"
    )
    $lines | Set-Content -Path $bat -Encoding ASCII

    & cmd /c $bat
    if ($LASTEXITCODE -ne 0) { throw "build failed" }

    $exe = Join-Path $buildDir "$appName.exe"
    if (-not (Test-Path $exe)) { throw "$appName.exe not produced" }
    Write-Host "built    : $exe" -ForegroundColor Green

    if ($Deploy) {
        $release = Join-Path $root "release"
        if (Test-Path $release) { Remove-Item $release -Recurse -Force }
        New-Item -ItemType Directory -Force -Path $release | Out-Null
        Copy-Item $exe $release
        $size = [math]::Round((Get-Item (Join-Path $release "$appName.exe")).Length / 1MB, 2)
        Write-Host "released : $release\$appName.exe ($size MB, no Qt DLLs needed)" -ForegroundColor Green
    }
    exit 0
}

# ---------------------------------------------------------------------------
# shared Qt: regular MSBuild build + windeployqt
# ---------------------------------------------------------------------------
$buildDir = Join-Path $root "build"
if ($Clean -and (Test-Path $buildDir)) { Remove-Item $buildDir -Recurse -Force }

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

if ($Deploy) {
    $windeployqt = Join-Path $QtPrefix "bin\windeployqt.exe"
    if (-not (Test-Path $windeployqt)) { throw "windeployqt not found: $windeployqt" }

    $dist = Join-Path $root "dist"
    if (Test-Path $dist) { Remove-Item $dist -Recurse -Force }
    New-Item -ItemType Directory -Force -Path $dist | Out-Null
    Copy-Item $exe.FullName $dist

    $deployArgs = @("--no-translations", "--no-opengl-sw", "--no-system-d3d-compiler", "--no-compiler-runtime")
    if ($Config -eq "Release") { $deployArgs += "--release" } else { $deployArgs += "--debug" }
    & $windeployqt @deployArgs (Join-Path $dist "$appName.exe")
    if ($LASTEXITCODE -ne 0) { throw "windeployqt failed" }
    Write-Host "deployed : $dist" -ForegroundColor Green
}
