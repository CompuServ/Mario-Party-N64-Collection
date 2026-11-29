<#
Makes the next alpha release for testers from the newest packaged build: bin\alpha-NN (01, 02, ...) holding the
player's folder ("Mario Party N64 Collection": the launcher, MP1, MP2, MP3 and a README) and its zip. Nothing
ROM-derived but the programs themselves goes in: no ROMs, saves or graphics cache (each lives in the player's data
folder and is made there); the script stops if any such file turns up in the folder.

An alpha is made only when the newest bin\build-NNN is newer than the last alpha's build (docs\alphas.txt: one line
an alpha, "alpha-NN build-NNN date"). The zip stays local: the user publishes releases on GitHub themselves.

  powershell -ExecutionPolicy Bypass -File tools\release_alpha.ps1 [-Build 34] [-Notes "what to try"]
#>
param(
    [int]$Build = 0,
    [string]$Notes = ""
)

$ErrorActionPreference = "Stop"
$root = Resolve-Path "$PSScriptRoot\.."
$bin = "$root\bin"
$log = "$root\docs\alphas.txt"

# The build: the one asked for, else the newest.
$builds = Get-ChildItem $bin -Directory | Where-Object { $_.Name -match '^build-(\d{3})$' } |
    Sort-Object { [int]$_.Name.Substring(6) }
if ($Build -gt 0) {
    $source = $builds | Where-Object { [int]$_.Name.Substring(6) -eq $Build }
} else {
    $source = $builds | Select-Object -Last 1
}
if (-not $source) {
    throw "no bin\build-NNN to release"
}
$buildNumber = [int]$source.Name.Substring(6)

# The last alpha, and its build: a new alpha only for a newer build.
$entries = @()
if (Test-Path $log) {
    $entries = Get-Content $log | Where-Object { $_ -match '^alpha-(\d+)\s+build-(\d+)' } | ForEach-Object {
        [pscustomobject]@{ Alpha = [int]$Matches[1]; Build = [int]$Matches[2] }
    }
}
$lastAlpha = ($entries | Measure-Object -Property Alpha -Maximum).Maximum
$lastBuild = ($entries | Measure-Object -Property Build -Maximum).Maximum
if ($null -eq $lastAlpha) { $lastAlpha = 0 }
if ($null -eq $lastBuild) { $lastBuild = 0 }
if ($buildNumber -le $lastBuild) {
    throw ("build-{0:D3} is not newer than the last alpha's build (build-{1:D3}): nothing to release" -f $buildNumber, $lastBuild)
}
$alpha = "alpha-{0:D2}" -f ($lastAlpha + 1)
$out = "$bin\$alpha"
if (Test-Path $out) {
    throw "$out already exists"
}

# The player's folder.
$stage = "$out\Mario Party N64 Collection"
New-Item -ItemType Directory -Force $stage | Out-Null
Copy-Item "$($source.FullName)\Mario Party Collection.exe" $stage
foreach ($game in "MP1", "MP2", "MP3") {
    Copy-Item "$($source.FullName)\$game" $stage -Recurse
}
$readme = @"
Mario Party N64 Collection - $alpha (build-$('{0:D3}' -f $buildNumber)), Windows x64

You need your own Mario Party 1, 2 and 3 (USA) ROMs (.z64). None are included.

1. Unzip anywhere and run "Mario Party Collection.exe".
2. Mario Party 1 asks for its ROM the first time: pick your Mario Party (USA) .z64.
3. In Mario Party 1, take the Warp Pipe (or the raft) and pick Mario Party 2 or 3:
   each asks for its own ROM the first time it starts.
4. After Mario Party 2's ROM is in, restart the collection once: some Mario Party 2
   pictures (practice-mode pills, the ready-up buttons) are taken from it at Mario Party 1's start.

Saves and settings live in %LOCALAPPDATA%\MarioPartyRecompiled, MarioParty2Recompiled,
MarioParty3Recompiled and MarioPartyCollection. This is a test build: back them up.
"@
if ($Notes) {
    $readme += "`r`nIn this alpha: $Notes`r`n"
}
$readme | Set-Content "$stage\README.txt" -Encoding ascii

# Nothing ROM-derived beyond the programs.
$bad = Get-ChildItem $stage -Recurse -File | Where-Object {
    $_.Extension -match '^\.(z64|v64|n64|eep|sra|fla)$' -or $_.FullName -match '\\(saves|cache)\\'
}
if ($bad) {
    Remove-Item $out -Recurse -Force
    throw ("ROM-derived files found, nothing released: " + (($bad | ForEach-Object { $_.Name }) -join ", "))
}

$zip = "$out\Mario-Party-N64-Collection-$alpha-windows-x64.zip"
Compress-Archive -Path $stage -DestinationPath $zip -CompressionLevel Optimal
if (-not (Test-Path $log)) {
    "# Alpha releases for testers: alpha-NN build-NNN date (tools\release_alpha.ps1). Zips stay local; the user publishes." |
        Set-Content $log -Encoding ascii
}
("{0} build-{1:D3} {2}" -f $alpha, $buildNumber, (Get-Date -Format "yyyy-MM-dd")) | Add-Content $log -Encoding ascii
"{0} from build-{1:D3}: {2} ({3:N1} MB)" -f $alpha, $buildNumber, $zip, ((Get-Item $zip).Length / 1MB)
