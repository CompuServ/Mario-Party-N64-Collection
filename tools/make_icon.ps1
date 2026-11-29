<#
Draws the collection launcher's icon from plain shapes: three dice showing 1, 2 and 3 (Mario Party 1 to 3), red, blue
and green, two at the back and one in front. Writes src\launcher\collection.ico (16, 24, 32, 48, 64, 128 and 256 px)
and src\launcher\collection_icon.png (1024 px, for launchers that import a picture: Steam's grid, the
Xbox app, Playnite); 256 px as PNG, the smaller ones as 32-bit bitmaps. Run once after changing the drawing; build_launcher.cmd compiles the .ico into the exe.

  powershell -ExecutionPolicy Bypass -File tools\make_icon.ps1
#>
Add-Type -AssemblyName System.Drawing
$root = Split-Path $PSScriptRoot
$outIco = "$root\src\launcher\collection.ico"
$outPng = "$root\src\launcher\collection_icon.png"
$S = 1024

function New-RoundRect([single]$x, [single]$y, [single]$w, [single]$h, [single]$r) {
    $p = New-Object System.Drawing.Drawing2D.GraphicsPath
    $d = 2 * $r
    $p.AddArc($x, $y, $d, $d, 180, 90)
    $p.AddArc($x + $w - $d, $y, $d, $d, 270, 90)
    $p.AddArc($x + $w - $d, $y + $h - $d, $d, $d, 0, 90)
    $p.AddArc($x, $y + $h - $d, $d, $d, 90, 90)
    $p.CloseFigure()
    return $p
}

# One die centred at (cx, cy), side n, turned by angle degrees, its face colour light..dark, showing pips (1-3).
function Draw-Die($g, [single]$cx, [single]$cy, [single]$n, [single]$angle, $light, $dark, [int]$pips) {
    $state = $g.Save()
    $g.TranslateTransform($cx, $cy)
    $g.RotateTransform($angle)
    $h = $n / 2
    $r = $n * 0.2
    # Shadow below.
    $shadow = New-RoundRect (-$h + $n * 0.04) (-$h + $n * 0.07) $n $n $r
    $g.FillPath((New-Object System.Drawing.SolidBrush ([System.Drawing.Color]::FromArgb(110, 0, 0, 0))), $shadow)
    # Body: a vertical gradient, a dark rim.
    $body = New-RoundRect (-$h) (-$h) $n $n $r
    $rect = New-Object System.Drawing.RectangleF (-$h), (-$h), $n, $n
    $grad = New-Object System.Drawing.Drawing2D.LinearGradientBrush $rect, $light, $dark, 90
    $g.FillPath($grad, $body)
    # A gloss on the upper half.
    $gloss = New-RoundRect (-$h + $n * 0.08) (-$h + $n * 0.06) ($n * 0.84) ($n * 0.42) ($r * 0.8)
    $grect = New-Object System.Drawing.RectangleF (-$h), (-$h), $n, ($n * 0.5)
    $gbrush = New-Object System.Drawing.Drawing2D.LinearGradientBrush $grect, ([System.Drawing.Color]::FromArgb(150, 255, 255, 255)), ([System.Drawing.Color]::FromArgb(0, 255, 255, 255)), 90
    $g.FillPath($gbrush, $gloss)
    $pen = New-Object System.Drawing.Pen ([System.Drawing.Color]::FromArgb(255, 30, 30, 40)), ($n * 0.035)
    $pen.LineJoin = [System.Drawing.Drawing2D.LineJoin]::Round
    $g.DrawPath($pen, $body)
    # Pips: big enough to read at 32 px.
    $pr = $n * ($(if ($pips -eq 1) { 0.15 } else { 0.115 }))
    $o = $n * 0.25
    $spots = switch ($pips) {
        1 { , @(0, 0) }
        2 { @(-$o, -$o), @($o, $o) }
        3 { @(-$o, -$o), @(0, 0), @($o, $o) }
    }
    foreach ($s in $spots) {
        $g.FillEllipse((New-Object System.Drawing.SolidBrush ([System.Drawing.Color]::FromArgb(90, 0, 0, 0))), $s[0] - $pr, $s[1] - $pr + $n * 0.02, 2 * $pr, 2 * $pr)
        $g.FillEllipse([System.Drawing.Brushes]::White, $s[0] - $pr, $s[1] - $pr, 2 * $pr, 2 * $pr)
    }
    $g.Restore($state)
}

$big = New-Object System.Drawing.Bitmap $S, $S, ([System.Drawing.Imaging.PixelFormat]::Format32bppArgb)
$g = [System.Drawing.Graphics]::FromImage($big)
$g.SmoothingMode = [System.Drawing.Drawing2D.SmoothingMode]::AntiAlias
$g.Clear([System.Drawing.Color]::Transparent)
$n = 440
Draw-Die $g 285 300 $n -14 ([System.Drawing.Color]::FromArgb(255, 255, 110, 100)) ([System.Drawing.Color]::FromArgb(255, 190, 20, 30)) 1
Draw-Die $g 740 300 $n 12 ([System.Drawing.Color]::FromArgb(255, 110, 170, 255)) ([System.Drawing.Color]::FromArgb(255, 20, 70, 200)) 2
Draw-Die $g 512 700 $n -3 ([System.Drawing.Color]::FromArgb(255, 120, 225, 110)) ([System.Drawing.Color]::FromArgb(255, 20, 140, 40)) 3
$g.Dispose()
$big.Save($outPng, [System.Drawing.Imaging.ImageFormat]::Png)

# Each size scaled down from the big one: 256 as PNG (Windows Vista and later), the smaller ones as 32-bit bitmaps.
$sizes = 256, 128, 64, 48, 32, 24, 16
$images = foreach ($size in $sizes) {
    $bmp = New-Object System.Drawing.Bitmap $size, $size, ([System.Drawing.Imaging.PixelFormat]::Format32bppArgb)
    $sg = [System.Drawing.Graphics]::FromImage($bmp)
    $sg.InterpolationMode = [System.Drawing.Drawing2D.InterpolationMode]::HighQualityBicubic
    $sg.PixelOffsetMode = [System.Drawing.Drawing2D.PixelOffsetMode]::HighQuality
    $sg.DrawImage($big, 0, 0, $size, $size)
    $sg.Dispose()
    $ms = New-Object System.IO.MemoryStream
    if ($size -ge 256) {
        $bmp.Save($ms, [System.Drawing.Imaging.ImageFormat]::Png)
    } else {
        # The classic entry: a BITMAPINFOHEADER (height doubled), 32-bit BGRA rows bottom-up, an empty AND mask.
        $bw = New-Object System.IO.BinaryWriter $ms
        $bw.Write([uint32]40); $bw.Write([int32]$size); $bw.Write([int32]($size * 2))
        $bw.Write([uint16]1); $bw.Write([uint16]32); $bw.Write([uint32]0)
        $maskRow = [int]([math]::Ceiling($size / 32.0) * 4)
        $bw.Write([uint32]($size * $size * 4 + $maskRow * $size))
        $bw.Write([int32]0); $bw.Write([int32]0); $bw.Write([uint32]0); $bw.Write([uint32]0)
        for ($y = $size - 1; $y -ge 0; $y--) {
            for ($x = 0; $x -lt $size; $x++) {
                $c = $bmp.GetPixel($x, $y)
                $bw.Write([byte]$c.B); $bw.Write([byte]$c.G); $bw.Write([byte]$c.R); $bw.Write([byte]$c.A)
            }
        }
        $bw.Write((New-Object byte[] ($maskRow * $size)))
        $bw.Flush()
    }
    , $ms.ToArray()
}
$out = New-Object System.IO.MemoryStream
$w = New-Object System.IO.BinaryWriter $out
$w.Write([uint16]0); $w.Write([uint16]1); $w.Write([uint16]$sizes.Count)
$offset = 6 + 16 * $sizes.Count
for ($i = 0; $i -lt $sizes.Count; $i++) {
    $dim = if ($sizes[$i] -ge 256) { 0 } else { $sizes[$i] }
    $w.Write([byte]$dim); $w.Write([byte]$dim); $w.Write([byte]0); $w.Write([byte]0)
    $w.Write([uint16]1); $w.Write([uint16]32)
    $w.Write([uint32]$images[$i].Length); $w.Write([uint32]$offset)
    $offset += $images[$i].Length
}
foreach ($img in $images) { $w.Write($img) }
$w.Flush()
[System.IO.File]::WriteAllBytes($outIco, $out.ToArray())
"wrote $outIco ($($out.Length) bytes) and $outPng"
