<#
Plain shapes the collection's pictures are drawn from (dot-sourced by make_icon.ps1 and make_artwork.ps1): rounded
squares, dice showing 1-3, glossy round board spaces with a glow, five-pointed stars, dashed paths, outlined arrows and
outlined title text. Nothing is taken from the games; System.Drawing only.
#>
Add-Type -AssemblyName System.Drawing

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

function New-Argb([int]$a, [int]$r, [int]$g, [int]$b) { [System.Drawing.Color]::FromArgb($a, $r, $g, $b) }

# The three dice's colours (light, dark): red 1, blue 2, green 3.
$script:DieColours = @(
    @((New-Argb 255 255 110 100), (New-Argb 255 190 20 30)),
    @((New-Argb 255 110 170 255), (New-Argb 255 20 70 200)),
    @((New-Argb 255 120 225 110), (New-Argb 255 20 140 40))
)

# One die centred at (cx, cy), side n, turned by angle degrees, its face colour light..dark, showing pips (1-3).
function Draw-Die($g, [single]$cx, [single]$cy, [single]$n, [single]$angle, $light, $dark, [int]$pips) {
    $state = $g.Save()
    $g.TranslateTransform($cx, $cy)
    $g.RotateTransform($angle)
    $h = $n / 2
    $r = $n * 0.2
    $shadow = New-RoundRect (-$h + $n * 0.04) (-$h + $n * 0.07) $n $n $r
    $g.FillPath((New-Object System.Drawing.SolidBrush (New-Argb 110 0 0 0)), $shadow)
    $body = New-RoundRect (-$h) (-$h) $n $n $r
    $rect = New-Object System.Drawing.RectangleF (-$h), (-$h), $n, $n
    $grad = New-Object System.Drawing.Drawing2D.LinearGradientBrush $rect, $light, $dark, 90
    $g.FillPath($grad, $body)
    $gloss = New-RoundRect (-$h + $n * 0.08) (-$h + $n * 0.06) ($n * 0.84) ($n * 0.42) ($r * 0.8)
    $grect = New-Object System.Drawing.RectangleF (-$h), (-$h), $n, ($n * 0.5)
    $gbrush = New-Object System.Drawing.Drawing2D.LinearGradientBrush $grect, (New-Argb 150 255 255 255), (New-Argb 0 255 255 255), 90
    $g.FillPath($gbrush, $gloss)
    $pen = New-Object System.Drawing.Pen (New-Argb 255 30 30 40), ($n * 0.035)
    $pen.LineJoin = [System.Drawing.Drawing2D.LineJoin]::Round
    $g.DrawPath($pen, $body)
    $pr = $n * ($(if ($pips -eq 1) { 0.15 } else { 0.115 }))
    $o = $n * 0.25
    $spots = switch ($pips) {
        1 { , @(0, 0) }
        2 { @(-$o, -$o), @($o, $o) }
        3 { @(-$o, -$o), @(0, 0), @($o, $o) }
    }
    foreach ($s in $spots) {
        $g.FillEllipse((New-Object System.Drawing.SolidBrush (New-Argb 90 0 0 0)), $s[0] - $pr, $s[1] - $pr + $n * 0.02, 2 * $pr, 2 * $pr)
        $g.FillEllipse([System.Drawing.Brushes]::White, $s[0] - $pr, $s[1] - $pr, 2 * $pr, 2 * $pr)
    }
    $g.Restore($state)
}

# The three dice together (1 and 2 at the back, 3 in front), centred at (cx, cy), about size across.
function Draw-DiceGroup($g, [single]$cx, [single]$cy, [single]$size) {
    $k = $size / 1024
    $n = 440 * $k
    Draw-Die $g ($cx + (285 - 512) * $k) ($cy + (300 - 512) * $k) $n -14 $DieColours[0][0] $DieColours[0][1] 1
    Draw-Die $g ($cx + (740 - 512) * $k) ($cy + (300 - 512) * $k) $n 12 $DieColours[1][0] $DieColours[1][1] 2
    Draw-Die $g ($cx + (512 - 512) * $k) ($cy + (700 - 512) * $k) $n -3 $DieColours[2][0] $DieColours[2][1] 3
}

# A round board space: a glossy sphere of colour (red, blue, green) with a soft glow of its colour around it.
function Draw-Space($g, [single]$cx, [single]$cy, [single]$r, [string]$colour, [int]$alpha = 255) {
    $c = switch ($colour) {
        'red' { @(255, 90, 90), @(200, 0, 20), @(110, 0, 10) }
        'blue' { @(120, 190, 255), @(20, 90, 230), @(10, 40, 130) }
        default { @(140, 235, 130), @(30, 160, 50), @(10, 90, 25) }
    }
    $a = [single]$alpha / 255
    # Glow: its colour fading out to 1.35 times the radius.
    $gr = $r * 1.35
    $glowPath = New-Object System.Drawing.Drawing2D.GraphicsPath
    $glowPath.AddEllipse($cx - $gr, $cy - $gr, 2 * $gr, 2 * $gr)
    $glow = New-Object System.Drawing.Drawing2D.PathGradientBrush $glowPath
    $glow.CenterColor = New-Argb ([int](150 * $a)) $c[1][0] $c[1][1] $c[1][2]
    $glow.SurroundColors = @(New-Argb 0 $c[1][0] $c[1][1] $c[1][2])
    $glowBlend = New-Object System.Drawing.Drawing2D.Blend 3
    $glowBlend.Factors = @([single]0, [single]0.6, [single]1)
    $glowBlend.Positions = @([single]0, [single]0.3, [single]1)
    $glow.Blend = $glowBlend
    $g.FillPath($glow, $glowPath)
    # Body: lit from the upper left.
    $path = New-Object System.Drawing.Drawing2D.GraphicsPath
    $path.AddEllipse($cx - $r, $cy - $r, 2 * $r, 2 * $r)
    $brush = New-Object System.Drawing.Drawing2D.PathGradientBrush $path
    $brush.CenterPoint = New-Object System.Drawing.PointF ($cx - $r * 0.25), ($cy - $r * 0.3)
    $brush.CenterColor = New-Argb $alpha $c[0][0] $c[0][1] $c[0][2]
    $brush.SurroundColors = @(New-Argb $alpha $c[2][0] $c[2][1] $c[2][2])
    $blend = New-Object System.Drawing.Drawing2D.ColorBlend 3
    $blend.Colors = @((New-Argb $alpha $c[2][0] $c[2][1] $c[2][2]), (New-Argb $alpha $c[1][0] $c[1][1] $c[1][2]), (New-Argb $alpha $c[0][0] $c[0][1] $c[0][2]))
    $blend.Positions = @([single]0, [single]0.45, [single]1)
    $brush.InterpolationColors = $blend
    $g.FillPath($brush, $path)
    # Highlight.
    $hw = $r * 1.1; $hh = $r * 0.75
    $hrect = New-Object System.Drawing.RectangleF ($cx - $hw / 2), ($cy - $r * 0.92), $hw, $hh
    $hbrush = New-Object System.Drawing.Drawing2D.LinearGradientBrush $hrect, (New-Argb ([int](190 * $a)) 255 255 255), (New-Argb 0 255 255 255), 90
    $g.FillEllipse($hbrush, $hrect)
}

function Draw-Star($g, [single]$cx, [single]$cy, [single]$r, [single]$angle, $colour) {
    $pts = for ($i = 0; $i -lt 10; $i++) {
        $rr = if ($i % 2 -eq 0) { $r } else { $r * 0.45 }
        $t = ($angle - 90 + 36 * $i) * [math]::PI / 180
        New-Object System.Drawing.PointF ($cx + $rr * [math]::Cos($t)), ($cy + $rr * [math]::Sin($t))
    }
    $g.FillPolygon((New-Object System.Drawing.SolidBrush $colour), [System.Drawing.PointF[]]$pts)
}

# A dashed curve through four points (a board's path).
function Draw-DashedPath($g, $points, [single]$width, $colour) {
    $pen = New-Object System.Drawing.Pen $colour, $width
    $pen.DashStyle = [System.Drawing.Drawing2D.DashStyle]::Dash
    $pen.DashCap = [System.Drawing.Drawing2D.DashCap]::Round
    $g.DrawBezier($pen, $points[0], $points[1], $points[2], $points[3])
}

# An outlined arrow at (cx, cy), length l, pointing at angle degrees.
function Draw-Arrow($g, [single]$cx, [single]$cy, [single]$l, [single]$angle, $colour) {
    $state = $g.Save()
    $g.TranslateTransform($cx, $cy)
    $g.RotateTransform($angle)
    $w = $l * 0.16; $hw = $l * 0.36; $hl = $l * 0.4
    $pts = @(
        (New-Object System.Drawing.PointF (-$l / 2), (-$w / 2)), (New-Object System.Drawing.PointF ($l / 2 - $hl), (-$w / 2)),
        (New-Object System.Drawing.PointF ($l / 2 - $hl), (-$hw / 2)), (New-Object System.Drawing.PointF ($l / 2), 0),
        (New-Object System.Drawing.PointF ($l / 2 - $hl), ($hw / 2)), (New-Object System.Drawing.PointF ($l / 2 - $hl), ($w / 2)),
        (New-Object System.Drawing.PointF (-$l / 2), ($w / 2)))
    $g.FillPolygon([System.Drawing.Brushes]::White, [System.Drawing.PointF[]]$pts)
    $pen = New-Object System.Drawing.Pen $colour, ($l * 0.03)
    $pen.LineJoin = [System.Drawing.Drawing2D.LineJoin]::Miter
    $g.DrawPolygon($pen, [System.Drawing.PointF[]]$pts)
    $g.Restore($state)
}

# Title text centred on (cx, top): a white rim, a dark blue outline and a blue gradient face.
function Draw-Title($g, [string]$text, [single]$cx, [single]$top, [single]$em, [string]$family = "Segoe UI Black") {
    $ff = New-Object System.Drawing.FontFamily $family
    $fmt = New-Object System.Drawing.StringFormat
    $fmt.Alignment = [System.Drawing.StringAlignment]::Center
    $path = New-Object System.Drawing.Drawing2D.GraphicsPath
    $path.AddString($text, $ff, [int][System.Drawing.FontStyle]::Regular, $em, (New-Object System.Drawing.PointF $cx, $top), $fmt)
    $b = $path.GetBounds()
    $outer = New-Object System.Drawing.Pen ([System.Drawing.Color]::White), ($em * 0.22)
    $outer.LineJoin = [System.Drawing.Drawing2D.LineJoin]::Round
    $g.DrawPath($outer, $path)
    $edge = New-Object System.Drawing.Pen (New-Argb 255 15 30 90), ($em * 0.1)
    $edge.LineJoin = [System.Drawing.Drawing2D.LineJoin]::Round
    $g.DrawPath($edge, $path)
    $face = New-Object System.Drawing.Drawing2D.LinearGradientBrush $b, (New-Argb 255 70 130 255), (New-Argb 255 20 55 200), 90
    $g.FillPath($face, $path)
    return $b
}

function New-Canvas([int]$w, [int]$h) {
    $bmp = New-Object System.Drawing.Bitmap $w, $h, ([System.Drawing.Imaging.PixelFormat]::Format32bppArgb)
    $g = [System.Drawing.Graphics]::FromImage($bmp)
    $g.SmoothingMode = [System.Drawing.Drawing2D.SmoothingMode]::AntiAlias
    $g.TextRenderingHint = [System.Drawing.Text.TextRenderingHint]::AntiAliasGridFit
    $g.Clear([System.Drawing.Color]::Transparent)
    return @($bmp, $g)
}
