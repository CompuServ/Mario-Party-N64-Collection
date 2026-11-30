param([string]$Dump, [string]$Out)
# Walks F3DEX2 display lists in an RDRAM dump (8 MB from 0x80000000, e.g. from Mario Party 2's recomp_collection_dump
# native, called once from a patch while debugging), notes each texture drawn (address, format, size, width, height,
# palette) and renders them into a contact sheet. Reads the user's own running game; nothing from it is kept in git.
#   powershell -File tools\dl_textures.ps1 -Dump <dump.bin> -Out <sheet.png>
# The display list ranges scanned are Mario Party 2's (its graphics task buffers); adjust $ranges for another game.
Add-Type -AssemblyName System.Drawing
$b = [IO.File]::ReadAllBytes($Dump)
function W([int]$o) { ([uint32]$b[$o] -shl 24) -bor ([uint32]$b[$o+1] -shl 16) -bor ([uint32]$b[$o+2] -shl 8) -bor [uint32]$b[$o+3] }
$seg = @{}
$tex = @{}
$tlut = 0; $timg = 0; $timgFmt = 0; $timgSiz = 0
$tileFmt = @{}; $tileSiz = @{}; $tileLine = @{}; $tileTmem = @{}
$loadAddr = @{}   # tmem -> (addr)
$ranges = @(@(0x1E0000, 0x270000), @(0x400000, 0x408000))
function Resolve-Addr([uint32]$a) {
    $s = [int](($a -shr 24) -band 0x0F)
    if (($a -band 0xFF000000) -eq 0x80000000) { return [int]($a -band 0x7FFFFF) }
    if ($seg.ContainsKey($s)) { return [int](($seg[$s] + ($a -band 0xFFFFFF)) -band 0x7FFFFF) }
    return -1
}
foreach ($r in $ranges) {
    for ($o = $r[0]; $o -lt $r[1]; $o += 8) {
        $op = $b[$o]
        $w0 = W $o; $w1 = W ($o + 4)
        switch ($op) {
            0xDB { if ((($w0 -shr 16) -band 0xFF) -eq 6) { $seg[[int](($w0 -band 0xFFFF) / 4)] = [int]($w1 -band 0xFFFFFF) } }
            0xFD { $timg = Resolve-Addr $w1; $timgFmt = ($w0 -shr 21) -band 7; $timgSiz = ($w0 -shr 19) -band 3 }
            0xF0 { $tlut = $timg }
            0xF5 { $t = [int](($w1 -shr 24) -band 7); $tileFmt[$t] = [int](($w0 -shr 21) -band 7); $tileSiz[$t] = [int](($w0 -shr 19) -band 3); $tileLine[$t] = [int](($w0 -shr 9) -band 0x1FF); $tileTmem[$t] = [int]($w0 -band 0x1FF) }
            0xF3 { $tt = $tileTmem[[int](($w1 -shr 24) -band 7)]; if ($null -eq $tt) { $tt = 0 }; $loadAddr[[int]$tt] = $timg }
            0xF4 { $tt = $tileTmem[[int](($w1 -shr 24) -band 7)]; if ($null -eq $tt) { $tt = 0 }; $loadAddr[[int]$tt] = $timg }
            0xF2 {
                $t = [int](($w1 -shr 24) -band 7)
                if ($t -ne 0 -or -not $tileFmt.ContainsKey(0)) { continue }
                $uls = (($w0 -shr 12) -band 0xFFF) -shr 2; $ult = ($w0 -band 0xFFF) -shr 2
                $lrs = (($w1 -shr 12) -band 0xFFF) -shr 2; $lrt = ($w1 -band 0xFFF) -shr 2
                $wd = [int]($lrs - $uls + 1); $ht = [int]($lrt - $ult + 1)
                $tt0 = $tileTmem[0]; if ($null -eq $tt0) { $tt0 = 0 }; $addr = $loadAddr[[int]$tt0]
                if ($null -eq $addr -or $addr -lt 0 -or $wd -le 0 -or $ht -le 0 -or $wd -gt 512 -or $ht -gt 512) { continue }
                $key = "{0:X6}" -f $addr
                if (-not $tex.ContainsKey($key)) {
                    $tex[$key] = [pscustomobject]@{ Addr = [int]$addr; Fmt = $tileFmt[0]; Siz = $tileSiz[0]; W = $wd; H = $ht; Tlut = [int]$tlut; Dl = $o; Uls = $uls; Ult = $ult }
                }
            }
        }
    }
}
function Get-C16([int]$o) { $v = ([int]$b[$o] -shl 8) -bor $b[$o + 1]; $a = if ($v -band 1) { 255 } else { 0 }; [System.Drawing.Color]::FromArgb($a, ((($v -shr 11) -band 31) * 255 / 31), ((($v -shr 6) -band 31) * 255 / 31), ((($v -shr 1) -band 31) * 255 / 31)) }
$list = $tex.Values | Sort-Object Addr
$cols = 8; $cell = 140
$sheet = New-Object System.Drawing.Bitmap ($cols * $cell), ([math]::Ceiling($list.Count / $cols) * ($cell + 14))
$g = [System.Drawing.Graphics]::FromImage($sheet); $g.Clear([System.Drawing.Color]::FromArgb(40, 40, 60))
$i = 0
foreach ($t in $list) {
    $bmp = New-Object System.Drawing.Bitmap $t.W, $t.H
    for ($y = 0; $y -lt $t.H; $y++) {
        for ($x = 0; $x -lt $t.W; $x++) {
            $c = [System.Drawing.Color]::Magenta
            $p = $y * $t.W + $x
            if ($t.Fmt -eq 2 -and $t.Siz -eq 1) { $c = Get-C16 ($t.Tlut + 2 * $b[$t.Addr + $p]) }
            elseif ($t.Fmt -eq 2 -and $t.Siz -eq 0) { $v = $b[$t.Addr + [int]($p / 2)]; $n = if ($p % 2 -eq 0) { $v -shr 4 } else { $v -band 15 }; $c = Get-C16 ($t.Tlut + 2 * $n) }
            elseif ($t.Fmt -eq 0 -and $t.Siz -eq 2) { $c = Get-C16 ($t.Addr + 2 * $p) }
            elseif ($t.Fmt -eq 0 -and $t.Siz -eq 3) { $q = $t.Addr + 4 * $p; $c = [System.Drawing.Color]::FromArgb($b[$q + 3], $b[$q], $b[$q + 1], $b[$q + 2]) }
            elseif ($t.Fmt -eq 4 -and $t.Siz -eq 1) { $v = $b[$t.Addr + $p]; $c = [System.Drawing.Color]::FromArgb(255, ($v -band 0xF0), ($v -band 0xF0), ($v -band 0xF0)) }
            elseif ($t.Fmt -eq 3 -and $t.Siz -eq 2) { $v = $b[$t.Addr + 2 * $p]; $c = [System.Drawing.Color]::FromArgb($b[$t.Addr + 2 * $p + 1], $v, $v, $v) }
            $bmp.SetPixel($x, $y, $c)
        }
    }
    $sc = [math]::Min(($cell - 4) / $t.W, ($cell - 4) / $t.H)
    $cx = ($i % $cols) * $cell; $cy = [math]::Floor($i / $cols) * ($cell + 14)
    $g.InterpolationMode = 'NearestNeighbor'
    $g.DrawImage($bmp, $cx + 2, $cy + 2, [int]($t.W * $sc), [int]($t.H * $sc))
    $g.DrawString(("{0:X6} f{1}s{2} {3}x{4}" -f $t.Addr, $t.Fmt, $t.Siz, $t.W, $t.H), (New-Object System.Drawing.Font "Arial", 7), [System.Drawing.Brushes]::Yellow, $cx, $cy + $cell)
    $i++
}
$sheet.Save($Out)
$list | ForEach-Object { "{0:X6} fmt{1} siz{2} {3}x{4} tlut {5:X6} dl {6:X6} tile@{7},{8}" -f $_.Addr, $_.Fmt, $_.Siz, $_.W, $_.H, $_.Tlut, $_.Dl, $_.Uls, $_.Ult }
