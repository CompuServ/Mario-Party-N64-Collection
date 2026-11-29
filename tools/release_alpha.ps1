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
# Measure-Object gives a double; the formats below want whole numbers.
$lastAlpha = [int]$lastAlpha
$lastBuild = [int]$lastBuild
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
Copy-Item "$($source.FullName)\Mario Party Collection.png" $stage -ErrorAction SilentlyContinue
foreach ($extra in "artwork", "Playnite") {
    if (Test-Path "$($source.FullName)\$extra") { Copy-Item "$($source.FullName)\$extra" $stage -Recurse }
}
foreach ($game in "MP1", "MP2", "MP3") {
    Copy-Item "$($source.FullName)\$game" $stage -Recurse
}
$readme = @"
Mario Party N64 Collection - $alpha (build-$('{0:D3}' -f $buildNumber)), Windows x64

You need your own Mario Party 1, 2 and 3 (USA) ROMs (.z64, .v64 or .n64). None are included.

1. Unzip anywhere and run "Mario Party Collection.exe".
2. On the first screen choose "Load Game ROMs" and pick your ROMs: one, two or all three
   at once, in any order. The line under Start Game shows which are ready
   ("MP1 Ready | MP2 Not Ready | MP3 Ready").
3. Choose Start Game.

ROMs:
- Mario Party 1 (USA) is required: it is the collection's hub. Until it is loaded the first
  screen says "MP1 Required to Start".
- Mario Party 2 and 3 are optional. Without them you can still play all of Mario Party 1;
  picking a missing game from the Warp Pipe or raft shows "Please load the MP2 ROM" (or MP3)
  with Return to MP1 and Quit. Load it later from the first screen with "Load Game ROMs".

Save Data (Settings > Save Data):
- Shows Portable Mode and where each game's ROM and saves are kept.
- Portable Mode off: saves and settings live in %LOCALAPPDATA%\MarioPartyRecompiled,
  MarioParty2Recompiled, MarioParty3Recompiled and MarioPartyCollection.
- Portable Mode on: everything is kept beside the programs (MP1, MP2, MP3 and Data
  folders), so the whole folder can be moved. Anything missing there (a ROM, a save) is
  copied back from %LOCALAPPDATA% when the collection starts.
- Portable Mode starts on by itself under Wine or Proton (Steam Deck, Linux). Do not turn off
  Portable Mode if using SteamOS, WINE or you are using gaming handheld PC.

Game launchers: add "Mario Party Collection.exe" as an external game. Started from Steam, the
Xbox app, Epic, GOG Galaxy, Playnite, LaunchBox and similar launchers (or SteamOS, WINE,
Proton) it opens fullscreen. Pictures: "Mario Party Collection.png" (1024 px icon) and the
artwork folder (cover, banner, banner_wide, background, logo).
Playnite: drag "Playnite\Mario Party N64 Collection.pext" onto Playnite and restart it. Any entry
that runs "Mario Party Collection.exe" then gets its genre, release date, players, description
and pictures (or use Extensions > "Add or update Mario Party N64 Collection").
If a launcher still opens it windowed, send launcher.log (%LOCALAPPDATA%\MarioPartyCollection,
or Data\ in Portable Mode): it lists the programs that started the collection.

This is a test build: back up your saves.
"@
if ($Notes) {
    $readme += "`r`nIn this alpha: $Notes`r`n"
}
$readme | Set-Content "$stage\README.txt" -Encoding ascii

# Nothing ROM-derived beyond the programs.
$bad = Get-ChildItem $stage -Recurse -File | Where-Object {
    $_.Extension -match '^\.(z64|v64|n64|eep|sra|fla)$' -or $_.FullName -match '\\(saves|cache|Data)\\' -or
    $_.Name -in 'portable.txt', 'collection-settings.ini' -or
    $_.FullName -match '\\MP[123]\\(general|graphics|sound|controls|mods)\.json$'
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
