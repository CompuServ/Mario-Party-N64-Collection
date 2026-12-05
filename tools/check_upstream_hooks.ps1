<#
Before merging n64hub's main into a recomp's collection branch: lists where upstream's hooks meet the collection's.

  powershell -File tools\check_upstream_hooks.ps1 -Game 1 [-Ref origin/main]

For each of the collection's [[patches.hook]] entries (those in the branch's us.toml that upstream's us.toml at the last
merge, the merge base, doesn't have), it reports:
  SAME SPOT   upstream (at -Ref) hooks the same function at the same address: upstream wins (docs\UPSTREAM.md, the
              rule): the collection's hook is moved or dropped and its work redone around upstream's.
  SAME FUNC   upstream hooks the same function elsewhere, or changed its hooks there since the collection's base:
              read both before building.
It also lists upstream's natives (patches/syms.ld) at addresses the collection's natives use. Nothing is changed.
#>
param([Parameter(Mandatory)][int]$Game, [string]$Ref = "origin/main")
$root = Split-Path $PSScriptRoot
$repo = Join-Path $root "recomp\mp$Game"
function Get-Hooks([string]$text, [switch]$CollectionOnly) {
    $start = 0
    if ($CollectionOnly) {
        $start = $text.IndexOf("Mario Party N64 Collection")
        if ($start -lt 0) { return @() }
    }
    $body = $text.Substring($start)
    $hooks = @()
    foreach ($m in [regex]::Matches($body, '\[\[patches\.hook\]\]\s*\r?\nfunc\s*=\s*"([^"]+)"\s*\r?\nbefore_vram\s*=\s*(0x[0-9A-Fa-f]+)')) {
        $hooks += [pscustomobject]@{ Func = $m.Groups[1].Value; Vram = [Convert]::ToUInt32($m.Groups[2].Value, 16) }
    }
    $hooks
}
$ours = [IO.File]::ReadAllText((Join-Path $repo "us.toml"))
$collectionStart = $ours.IndexOf("Mario Party N64 Collection")
$all = Get-Hooks $ours
$upstreamText = (git -C $repo show "${Ref}:us.toml") -join "`n"
$upstream = Get-Hooks $upstreamText
$baseText = (git -C $repo show "$(git -C $repo merge-base HEAD $Ref):us.toml") -join "`n"
$base = Get-Hooks $baseText
$collection = @($all | Where-Object { $h = $_; -not ($base | Where-Object { $_.Func -eq $h.Func -and $_.Vram -eq $h.Vram }) })
$found = 0
foreach ($h in $collection) {
    $same = $upstream | Where-Object { $_.Func -eq $h.Func -and $_.Vram -eq $h.Vram }
    if ($same) { "SAME SPOT  {0} 0x{1:X8}" -f $h.Func, $h.Vram; $found++; continue }
    $up = @($upstream | Where-Object { $_.Func -eq $h.Func } | ForEach-Object { "0x{0:X8}" -f $_.Vram })
    $was = @($base | Where-Object { $_.Func -eq $h.Func } | ForEach-Object { "0x{0:X8}" -f $_.Vram })
    if ($up.Count -and ((Compare-Object $up $was) -ne $null)) {
        "SAME FUNC  {0} 0x{1:X8}: upstream now hooks it at {2} (was {3})" -f $h.Func, $h.Vram, ($up -join ","), ($(if ($was.Count) { $was -join "," } else { "none" }))
        $found++
    }
}
# Natives: the collection's addresses against upstream's.
$syms = [IO.File]::ReadAllText((Join-Path $repo "patches\syms.ld"))
$mine = [regex]::Matches($syms.Substring([Math]::Max(0, $syms.IndexOf("Mario Party N64 Collection"))), '(\w+)\s*=\s*(0x8F[0-9A-Fa-f]{6})') | ForEach-Object { [pscustomobject]@{ Name = $_.Groups[1].Value; Addr = $_.Groups[2].Value.ToUpper() } }
$upSyms = (git -C $repo show "${Ref}:patches/syms.ld") -join "`n"
foreach ($m in [regex]::Matches($upSyms, '(\w+)\s*=\s*(0x8F[0-9A-Fa-f]{6})')) {
    $clash = $mine | Where-Object { $_.Addr -eq $m.Groups[2].Value.ToUpper() -and $_.Name -ne $m.Groups[1].Value }
    if ($clash) { "NATIVE     upstream {0} at {1}, the collection's {2}: move the collection's after upstream's" -f $m.Groups[1].Value, $m.Groups[2].Value, $clash.Name; $found++ }
}
"mp${Game}: $($collection.Count) collection hooks checked against $Ref, $found to look at"

