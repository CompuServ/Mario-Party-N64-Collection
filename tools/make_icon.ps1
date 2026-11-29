<#
Draws the collection launcher's icon from plain shapes: three dice showing 1, 2 and 3 (Mario Party 1 to 3), red, blue
and green, two at the back and one in front. Writes src\launcher\collection.ico (16, 24, 32, 48, 64, 128 and 256 px)
and src\launcher\collection_icon.png (1024 px, for launchers that import a picture: Steam's grid, the
Xbox app, Playnite); 256 px as PNG, the smaller ones as 32-bit bitmaps. Run once after changing the drawing; build_launcher.cmd compiles the .ico into the exe.

  powershell -ExecutionPolicy Bypass -File tools\make_icon.ps1
#>
. "$PSScriptRoot\art_shapes.ps1"
$root = Split-Path $PSScriptRoot
$outIco = "$root\src\launcher\collection.ico"
$outPng = "$root\src\launcher\collection_icon.png"
$S = 1024

$big = New-Object System.Drawing.Bitmap $S, $S, ([System.Drawing.Imaging.PixelFormat]::Format32bppArgb)
$g = [System.Drawing.Graphics]::FromImage($big)
$g.SmoothingMode = [System.Drawing.Drawing2D.SmoothingMode]::AntiAlias
$g.Clear([System.Drawing.Color]::Transparent)
Draw-DiceGroup $g 512 512 1024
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
