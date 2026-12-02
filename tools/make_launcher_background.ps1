<#
The collection's launcher background: Mario Party 1's menu picture (recomp\mp1\icons\launcher_background.jpg, made for
the upstream project by a player, no art from the game) with the collection's notice drawn into its pixels, centred
at its bottom, so it shows behind the launcher's menu (the first start, or with no Mario Party 1 ROM) and isn't text
anyone can search the program for. Writes src\launcher\launcher_background.jpg, which Mario Party 1's build embeds in
place of the upstream picture (recomp\mp1 CMakeLists.txt).

  powershell -File tools\make_launcher_background.ps1
#>
param(
    [string]$Source = "recomp\mp1\icons\launcher_background.jpg",
    [string]$Out = "src\launcher\launcher_background.jpg",
    # About 14 point at the picture's size (1376 x 768): the window shows it scaled to fit.
    [float]$Size = 19
)
Set-Location (Split-Path $PSScriptRoot)
Add-Type -AssemblyName System.Drawing
# Two lines, as narrow as the picture's 4:3 middle (the launcher fills the window with it, so a 4:3 window shows only
# its middle 1024 of 1376), above the version label in the window's bottom-left corner.
$notice = "THIS SOFTWARE MUST NOT BE SOLD, NEITHER ALONE NOR AS PART OF A BUNDLE.`nYOU MUST USE YOUR PERSONAL COPY OF MP1, 2 & 3"
$maxWidth = 900
$bottom = 34
$src = [System.Drawing.Image]::FromFile((Resolve-Path $Source).Path)
$bmp = New-Object System.Drawing.Bitmap $src.Width, $src.Height
$g = [System.Drawing.Graphics]::FromImage($bmp)
$g.DrawImage($src, 0, 0, $src.Width, $src.Height)
$src.Dispose()
$g.SmoothingMode = "AntiAlias"
$g.TextRenderingHint = "AntiAliasGridFit"
$font = New-Object System.Drawing.Font "Arial", $Size, ([System.Drawing.FontStyle]::Bold), ([System.Drawing.GraphicsUnit]::Pixel)
$measure = $g.MeasureString($notice, $font)
# Narrower than the picture: smaller until it fits with a margin.
while ($measure.Width -gt $maxWidth -and $Size -gt 8) {
    $Size -= 0.5
    $font = New-Object System.Drawing.Font "Arial", $Size, ([System.Drawing.FontStyle]::Bold), ([System.Drawing.GraphicsUnit]::Pixel)
    $measure = $g.MeasureString($notice, $font)
}
$x = ($bmp.Width - $measure.Width) / 2
$y = $bmp.Height - $measure.Height - $bottom
# A dark band under it and an outline round each letter, so it reads on any part of the picture.
$band = New-Object System.Drawing.SolidBrush ([System.Drawing.Color]::FromArgb(120, 0, 0, 0))
$g.FillRectangle($band, $x - 16, $y - 6, $measure.Width + 32, $measure.Height + 12)
$centred = New-Object System.Drawing.StringFormat; $centred.Alignment = "Center"
$path = New-Object System.Drawing.Drawing2D.GraphicsPath
$path.AddString($notice, $font.FontFamily, [int]$font.Style, $font.Size, (New-Object System.Drawing.PointF ($bmp.Width / 2), $y), $centred)
$pen = New-Object System.Drawing.Pen ([System.Drawing.Color]::FromArgb(230, 0, 0, 0)), 3
$pen.LineJoin = "Round"
$g.DrawPath($pen, $path)
$g.FillPath([System.Drawing.Brushes]::White, $path)
$g.Dispose()
$codec = [System.Drawing.Imaging.ImageCodecInfo]::GetImageEncoders() | Where-Object { $_.MimeType -eq "image/jpeg" }
$params = New-Object System.Drawing.Imaging.EncoderParameters 1
$params.Param[0] = New-Object System.Drawing.Imaging.EncoderParameter ([System.Drawing.Imaging.Encoder]::Quality), 92L
New-Item -ItemType Directory (Split-Path $Out) -Force | Out-Null
$bmp.Save((Join-Path (Get-Location) $Out), $codec, $params)
$bmp.Dispose()
"$Out ($Size px)"

