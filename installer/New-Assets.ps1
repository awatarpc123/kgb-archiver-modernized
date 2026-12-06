<#
  Generates the logo PNGs of the sparse package from src\ico\kgb.ico (largest image, 48x48, scaled with high quality).
  Output: installer\sparse\Assets\{StoreLogo,Square44x44Logo,Square150x150Logo}.png - committed, run again only if the icon changes.
#>
$ErrorActionPreference = 'Stop'
Add-Type -AssemblyName System.Drawing
$ico = Join-Path $PSScriptRoot '..\src\ico\kgb.ico'
$dir = Join-Path $PSScriptRoot 'sparse\Assets'
New-Item -ItemType Directory -Force $dir | Out-Null
$icon = New-Object System.Drawing.Icon($ico, 48, 48)
$src = $icon.ToBitmap()
foreach ($spec in @(@('StoreLogo', 50), @('Square44x44Logo', 44), @('Square150x150Logo', 150))) {
    $size = $spec[1]
    $bmp = New-Object System.Drawing.Bitmap($size, $size, [System.Drawing.Imaging.PixelFormat]::Format32bppArgb)
    $g = [System.Drawing.Graphics]::FromImage($bmp)
    $g.Clear([System.Drawing.Color]::Transparent)
    $g.InterpolationMode = [System.Drawing.Drawing2D.InterpolationMode]::HighQualityBicubic
    $g.SmoothingMode = [System.Drawing.Drawing2D.SmoothingMode]::HighQuality
    $g.PixelOffsetMode = [System.Drawing.Drawing2D.PixelOffsetMode]::HighQuality
    $pad = [int]($size * 0.1)
    $g.DrawImage($src, $pad, $pad, $size - 2 * $pad, $size - 2 * $pad)
    $g.Dispose()
    $bmp.Save((Join-Path $dir "$($spec[0]).png"), [System.Drawing.Imaging.ImageFormat]::Png)
    $bmp.Dispose()
}
$src.Dispose(); $icon.Dispose()
Get-ChildItem $dir | Select-Object Name, Length
