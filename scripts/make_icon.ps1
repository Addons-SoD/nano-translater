# Generates res\app.ico: a blue gradient circle with a white "yi" (translate) glyph.
# Pure System.Drawing, no third-party dependencies. ASCII-only so Windows PowerShell 5.1 parses it.
Add-Type -AssemblyName System.Drawing

$resDir = Join-Path $PSScriptRoot "..\res"
New-Item -ItemType Directory -Force -Path $resDir | Out-Null
$icoPath = Join-Path $resDir "app.ico"

function New-IconPng([int]$size) {
    $bmp = New-Object System.Drawing.Bitmap($size, $size, [System.Drawing.Imaging.PixelFormat]::Format32bppArgb)
    $g = [System.Drawing.Graphics]::FromImage($bmp)
    $g.SmoothingMode = [System.Drawing.Drawing2D.SmoothingMode]::AntiAlias
    $g.TextRenderingHint = [System.Drawing.Text.TextRenderingHint]::AntiAliasGridFit
    $g.Clear([System.Drawing.Color]::Transparent)

    $rect = New-Object System.Drawing.Rectangle(0, 0, $size, $size)
    $brush = New-Object System.Drawing.Drawing2D.LinearGradientBrush(
        $rect,
        [System.Drawing.Color]::FromArgb(255, 110, 184, 255),
        [System.Drawing.Color]::FromArgb(255, 32, 102, 232),
        90)
    $g.FillEllipse($brush, 0, 0, $size - 1, $size - 1)

    $font = New-Object System.Drawing.Font(
        "Microsoft YaHei UI",
        [float]($size * 0.44),
        [System.Drawing.FontStyle]::Bold,
        [System.Drawing.GraphicsUnit]::Pixel)
    $fmt = New-Object System.Drawing.StringFormat
    $fmt.Alignment = [System.Drawing.StringAlignment]::Center
    $fmt.LineAlignment = [System.Drawing.StringAlignment]::Center
    $text = [string][char]0x8BD1
    $textRect = New-Object System.Drawing.RectangleF(0, 0, $size, $size)
    $g.DrawString($text, $font, [System.Drawing.Brushes]::White, $textRect, $fmt)

    $g.Dispose()
    $ms = New-Object System.IO.MemoryStream
    $bmp.Save($ms, [System.Drawing.Imaging.ImageFormat]::Png)
    $data = $ms.ToArray()
    $bmp.Dispose()
    $ms.Dispose()
    return ,$data
}

$sizes = @(16, 24, 32, 48, 64, 128, 256)
$entries = @()
foreach ($s in $sizes) {
    $entries += [pscustomobject]@{ size = $s; data = (New-IconPng $s) }
}

$ms = New-Object System.IO.MemoryStream
$bw = New-Object System.IO.BinaryWriter($ms)
$bw.Write([UInt16]0)
$bw.Write([UInt16]1)
$bw.Write([UInt16]$entries.Count)

$offset = 6 + 16 * $entries.Count
foreach ($e in $entries) {
    $dim = if ($e.size -ge 256) { 0 } else { $e.size }
    $bw.Write([byte]$dim)
    $bw.Write([byte]$dim)
    $bw.Write([byte]0)
    $bw.Write([byte]0)
    $bw.Write([UInt16]1)
    $bw.Write([UInt16]32)
    $bw.Write([UInt32]$e.data.Length)
    $bw.Write([UInt32]$offset)
    $offset += $e.data.Length
}
foreach ($e in $entries) {
    $bw.Write($e.data)
}
$bw.Flush()
[System.IO.File]::WriteAllBytes($icoPath, $ms.ToArray())
$bw.Dispose()
$ms.Dispose()

Write-Host "icon written: $icoPath"
