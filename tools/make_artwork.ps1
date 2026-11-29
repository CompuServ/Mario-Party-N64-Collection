<#
Draws the collection's library artwork from plain shapes (tools\art_shapes.ps1): the three dice (1, 2, 3) of its icon
on a white field of round red, blue and green board spaces, dashed paths, grey stars and outlined arrows, with the
title in blue. Writes src\launcher\artwork\ (package_build.ps1 copies it beside "Mario Party Collection.exe"):

  cover.png        1200 x 1800  portrait cover (Playnite's cover, Steam's library capsule 600 x 900 at 2x)
  banner.png       3840 x 1240  wide header without text (Steam's library hero; the logo goes over it)
  banner_wide.png  1840 x 860   wide capsule with the title (Steam's 920 x 430 at 2x, the Xbox app)
  background.png   1920 x 1080  16:9 backdrop without text (Playnite's background, Big Picture)
  logo.png         1600 x 640   the dice and the title on transparency (Steam's logo over the banner)

  powershell -ExecutionPolicy Bypass -File tools\make_artwork.ps1
#>
. "$PSScriptRoot\art_shapes.ps1"
$out = Join-Path (Split-Path $PSScriptRoot) "src\launcher\artwork"
New-Item -ItemType Directory -Force $out | Out-Null

$grey = New-Argb 255 150 150 158
$dash = New-Argb 255 175 175 185

# A point on one edge (0 left, 1 right, 2 top, 3 bottom).
function Get-EdgePoint($rnd, [int]$side, [int]$w, [int]$h) {
    $t = $rnd.NextDouble()
    switch ($side) {
        0 { New-Object System.Drawing.PointF 0, ($t * $h) }
        1 { New-Object System.Drawing.PointF $w, ($t * $h) }
        2 { New-Object System.Drawing.PointF ($t * $w), 0 }
        default { New-Object System.Drawing.PointF ($t * $w), $h }
    }
}

# The white field with board spaces, paths, stars and arrows, kept out of the clear rectangle (where the title goes).
function Draw-Field($g, [int]$w, [int]$h, [int]$seed, $clear) {
    $rect = New-Object System.Drawing.Rectangle 0, 0, $w, $h
    $path = New-Object System.Drawing.Drawing2D.GraphicsPath
    $path.AddEllipse(-$w * 0.3, -$h * 0.3, $w * 1.6, $h * 1.6)
    $bg = New-Object System.Drawing.Drawing2D.PathGradientBrush $path
    $bg.CenterColor = [System.Drawing.Color]::White
    $bg.SurroundColors = @(New-Argb 255 226 232 242)
    $g.FillRectangle($bg, $rect)
    $rnd = New-Object System.Random $seed
    $unit = [math]::Min($w, $h)
    # Nothing under the clear area (a little wider than it).
    if ($clear) {
        $keep = New-Object System.Drawing.Region (New-Object System.Drawing.Rectangle 0, 0, $w, $h)
        $hole = New-Object System.Drawing.Drawing2D.GraphicsPath
        $hole.AddEllipse($clear.X - $unit * 0.05, $clear.Y - $unit * 0.05, $clear.Width + $unit * 0.1, $clear.Height + $unit * 0.1)
        $keep.Exclude($hole)
        $g.Clip = $keep
    }
    # Dashed paths: loops from one edge to another, like a board's.
    for ($i = 0; $i -lt 3; $i++) {
        $side = $rnd.Next(4)
        $pts = @(
            (Get-EdgePoint $rnd $side $w $h),
            (New-Object System.Drawing.PointF ($rnd.NextDouble() * $w), ($rnd.NextDouble() * $h)),
            (New-Object System.Drawing.PointF ($rnd.NextDouble() * $w), ($rnd.NextDouble() * $h)),
            (Get-EdgePoint $rnd (($side + 1 + $rnd.Next(3)) % 4) $w $h))
        Draw-DashedPath $g $pts ($unit * 0.01) $dash
    }
    $g.ResetClip()
    # Board spaces, stars and arrows, placed where they don't cover the clear area.
    $colours = 'red', 'blue', 'green'
    $placed = @()
    $tries = 0
    while ($placed.Count -lt 22 -and $tries -lt 2000) {
        $tries++
        $r = $unit * (0.035 + $rnd.NextDouble() * 0.09)
        $x = $rnd.NextDouble() * $w; $y = $rnd.NextDouble() * $h
        $m = $r * 1.35 + $unit * 0.02
        if ($clear -and $x + $m -gt $clear.X -and $x - $m -lt $clear.Right -and $y + $m -gt $clear.Y -and $y - $m -lt $clear.Bottom) { continue }
        $hit = $false
        foreach ($p in $placed) { if ([math]::Sqrt(($p[0] - $x) * ($p[0] - $x) + ($p[1] - $y) * ($p[1] - $y)) -lt ($p[2] + $r) * 0.9) { $hit = $true; break } }
        if ($hit) { continue }
        $placed += , @($x, $y, $r)
        $kind = $rnd.Next(20)
        if ($kind -lt 13) {
            Draw-Space $g $x $y $r $colours[$placed.Count % 3]
        } elseif ($kind -lt 17) {
            Draw-Star $g $x $y ($r * 0.55) ($rnd.Next(72)) $grey
        } else {
            Draw-Arrow $g $x $y ($r * 2.2) ($rnd.Next(360)) $grey
        }
    }
    $g.ResetClip()
}

function Save-Png($bmp, [string]$name) {
    $bmp.Save((Join-Path $out $name), [System.Drawing.Imaging.ImageFormat]::Png)
    "wrote $name ($($bmp.Width) x $($bmp.Height))"
}

# The title block: the dice above "Mario Party" and "N64 Collection", centred on cx from top, width about w.
function Draw-Logo($g, [single]$cx, [single]$top, [single]$w) {
    Draw-DiceGroup $g $cx ($top + $w * 0.22) ($w * 0.44)
    $b = Draw-Title $g "Mario Party" $cx ($top + $w * 0.43) ($w * 0.17)
    Draw-Title $g "N64 Collection" $cx ($b.Bottom + $w * 0.02) ($w * 0.105) | Out-Null
}

# Cover.
$c = New-Canvas 1200 1800; $g = $c[1]
Draw-Field $g 1200 1800 11 (New-Object System.Drawing.Rectangle 60, 380, 1080, 1000)
Draw-Logo $g 600 420 1080
$g.Dispose(); Save-Png $c[0] "cover.png"

# Banner (hero): no text, the dice to the right of the middle (Steam puts its logo at the left).
$c = New-Canvas 3840 1240; $g = $c[1]
Draw-Field $g 3840 1240 23 (New-Object System.Drawing.Rectangle 2150, 150, 1050, 950)
Draw-DiceGroup $g 2680 620 900
$g.Dispose(); Save-Png $c[0] "banner.png"

# Wide capsule: dice at the left, title at the right.
$c = New-Canvas 1840 860; $g = $c[1]
Draw-Field $g 1840 860 37 (New-Object System.Drawing.Rectangle 90, 90, 1660, 680)
Draw-DiceGroup $g 430 430 620
$b = Draw-Title $g "Mario Party" 1270 250 165
Draw-Title $g "N64 Collection" 1270 ($b.Bottom + 30) 104 | Out-Null
$g.Dispose(); Save-Png $c[0] "banner_wide.png"

# Background: no text, the dice at the right third.
$c = New-Canvas 1920 1080; $g = $c[1]
Draw-Field $g 1920 1080 51 (New-Object System.Drawing.Rectangle 1080, 200, 700, 680)
Draw-DiceGroup $g 1430 540 640
$g.Dispose(); Save-Png $c[0] "background.png"

# Logo on transparency: dice at the left, title at the right.
$c = New-Canvas 1600 640; $g = $c[1]
Draw-DiceGroup $g 300 320 560
$b = Draw-Title $g "Mario Party" 1110 175 150
Draw-Title $g "N64 Collection" 1110 ($b.Bottom + 24) 95 | Out-Null
$g.Dispose(); Save-Png $c[0] "logo.png"
