param(
    [string]$Version = "6.8.0",
    [string]$OsBranch = "6.8",
    [string]$MirrorBase = "https://mirrors.tuna.tsinghua.edu.cn/qt/archive/qt",
    [switch]$KeepArchive
)

# Downloads the official qtbase source package and unpacks it into imported\qt.
# Useful when `git submodule update --init` is not possible (blocked/slow GitHub).
# The repository still records imported/qt as a git submodule; this is only a local shortcut.

$ErrorActionPreference = "Stop"
$root = Split-Path -Parent $PSScriptRoot
$imported = Join-Path $root "imported"
$target = Join-Path $imported "qt"
$pkgName = "qtbase-everywhere-src-$Version"
$url = "$MirrorBase/$OsBranch/$Version/submodules/$pkgName.tar.xz"
$archive = Join-Path $imported "qt-src-$Version.tar.xz"

New-Item -ItemType Directory -Force -Path $imported | Out-Null

if (Test-Path (Join-Path $target "CMakeLists.txt")) {
    Write-Host "imported\qt already contains sources, nothing to do." -ForegroundColor Green
    exit 0
}

Write-Host "downloading $url"
& curl.exe -L --retry 5 -C - -o $archive $url
if ($LASTEXITCODE -ne 0) { throw "download failed" }
$size = [math]::Round((Get-Item $archive).Length / 1MB, 2)
Write-Host "downloaded $size MB"

$sevenZip = "C:\Program Files\7-Zip\7z.exe"
if (-not (Test-Path $sevenZip)) {
    Write-Host "7-Zip not found at $sevenZip" -ForegroundColor Yellow
    Write-Host "Install 7-Zip or unpack $archive manually into imported\qt" -ForegroundColor Yellow
    exit 1
}

$tmp = Join-Path $imported "qt-src-tmp"
if (Test-Path $tmp) { Remove-Item $tmp -Recurse -Force }
New-Item -ItemType Directory -Force -Path $tmp | Out-Null

& $sevenZip x $archive "-o$tmp" -y | Out-Null
$tar = Get-ChildItem $tmp -Filter "*.tar" | Select-Object -First 1
if (-not $tar) { throw "expected a .tar file inside the archive" }

& $sevenZip x $tar.FullName "-o$tmp\src" -y | Out-Null
$srcDir = Get-ChildItem "$tmp\src" -Directory | Select-Object -First 1
if (-not $srcDir) { throw "source directory not found after unpacking" }

if (Test-Path $target) { Remove-Item $target -Recurse -Force }
Move-Item $srcDir.FullName $target
Remove-Item $tmp -Recurse -Force
if (-not $KeepArchive) { Remove-Item $archive -Force }

$files = (Get-ChildItem $target -Recurse -File | Measure-Object).Count
Write-Host "qtbase $Version unpacked into imported\qt ($files files)" -ForegroundColor Green
