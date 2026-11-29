# Mario Party N64 Collection: a Playnite script add-on (Playnite 10; installed by dragging "Mario Party N64
# Collection.pext" onto Playnite, or by copying this folder into Playnite's Extensions folder). Playnite reads no
# metadata file of its own beside a game, so this reads the collection's manifest beside its exe (Playnite\game.json:
# name, genre, release date, features, description, cover, background, icon):
# - as Playnite starts, every library entry that runs "Mario Party Collection.exe" (added by hand, by a scan, or by this
#   add-on) gets the manifest's details when it lacks them or they are from another build (play time kept);
# - Extensions > "Add or update Mario Party N64 Collection" asks for the exe and adds it (or updates its entry).

$script:ExeName = "Mario Party Collection.exe"

function GetMainMenuItems()
{
    param($getMainMenuItemsArgs)
    $item = New-Object Playnite.SDK.Plugins.ScriptMainMenuItem
    $item.Description = "Add or update Mario Party N64 Collection"
    $item.FunctionName = "AddMarioPartyCollection"
    $item.MenuSection = "@"
    return $item
}

function OnApplicationStarted()
{
    param($onApplicationStartedArgs)
    try {
        Update-CollectionEntries $false
    } catch {
        $__logger.Error("Mario Party N64 Collection: $($_.Exception.Message)")
    }
}

# A list of ids from names in one of the database's collections (each found by name, or added).
function Get-ItemIds($collection, $names)
{
    $ids = New-Object 'System.Collections.Generic.List[Guid]'
    foreach ($name in $names) {
        $ids.Add($collection.Add([string]$name).Id)
    }
    return , $ids
}

function Get-PlatformIds($specs)
{
    $ids = New-Object 'System.Collections.Generic.List[Guid]'
    foreach ($spec in $specs) {
        $platform = $PlayniteApi.Database.Platforms | Where-Object { $_.SpecificationId -eq $spec } | Select-Object -First 1
        if ($null -eq $platform) {
            $platform = $PlayniteApi.Database.Platforms.Add("PC (Windows)")
        }
        $ids.Add($platform.Id)
    }
    return , $ids
}

# The collection's exe a library entry runs (its play action's path, {InstallDir} and the like filled in), or $null.
function Get-CollectionExe($game)
{
    if ($null -eq $game.GameActions) {
        return $null
    }
    foreach ($action in $game.GameActions) {
        if ([string]::IsNullOrEmpty($action.Path)) {
            continue
        }
        $path = $PlayniteApi.ExpandGameVariables($game, $action.Path)
        if (-not [System.IO.Path]::IsPathRooted($path) -and $game.InstallDirectory) {
            $path = Join-Path $game.InstallDirectory $path
        }
        if ([System.IO.Path]::GetFileName($path) -eq $script:ExeName -and (Test-Path $path)) {
            return [System.IO.Path]::GetFullPath($path)
        }
    }
    return $null
}

function Read-Manifest([string]$exe)
{
    $manifest = Join-Path (Split-Path $exe) "Playnite\game.json"
    if (-not (Test-Path $manifest)) {
        return $null
    }
    return Get-Content $manifest -Raw -Encoding UTF8 | ConvertFrom-Json
}

# The manifest's details on a library entry (new or existing), which runs exe.
function Set-CollectionDetails($game, [string]$exe, $meta, [bool]$isNew)
{
    $dir = Split-Path $exe
    $game.Name = $meta.name
    $game.SortingName = $meta.sortingName
    $game.Version = $meta.version
    $game.Description = $meta.description
    $parts = $meta.releaseDate.Split("-")
    $game.ReleaseDate = New-Object Playnite.SDK.Models.ReleaseDate ([int]$parts[0]), ([int]$parts[1]), ([int]$parts[2])
    $game.GenreIds = Get-ItemIds $PlayniteApi.Database.Genres $meta.genres
    $game.FeatureIds = Get-ItemIds $PlayniteApi.Database.Features $meta.features
    $game.PlatformIds = Get-PlatformIds $meta.platforms
    $game.InstallDirectory = $dir
    $game.IsInstalled = $true

    $action = New-Object Playnite.SDK.Models.GameAction
    $action.Name = "Play"
    $action.Type = [Playnite.SDK.Models.GameActionType]::File
    $action.Path = $exe
    $action.WorkingDir = $dir
    $action.IsPlayAction = $true
    $game.GameActions = New-Object 'System.Collections.ObjectModel.ObservableCollection[Playnite.SDK.Models.GameAction]'
    $game.GameActions.Add($action)

    $links = New-Object 'System.Collections.ObjectModel.ObservableCollection[Playnite.SDK.Models.Link]'
    $links.Add((New-Object Playnite.SDK.Models.Link "GitHub", $meta.link))
    $game.Links = $links

    # Pictures copied into Playnite's own files (they stay if the collection's folder moves); old copies removed.
    foreach ($old in @($game.CoverImage, $game.BackgroundImage, $game.Icon)) {
        if (-not $isNew -and -not [string]::IsNullOrEmpty($old) -and -not [System.IO.Path]::IsPathRooted($old)) {
            $PlayniteApi.Database.RemoveFile($old)
        }
    }
    $cover = Join-Path $dir $meta.cover
    $background = Join-Path $dir $meta.background
    $icon = Join-Path $dir $meta.icon
    if (Test-Path $cover) { $game.CoverImage = $PlayniteApi.Database.AddFile($cover, $game.Id) }
    if (Test-Path $background) { $game.BackgroundImage = $PlayniteApi.Database.AddFile($background, $game.Id) }
    if (Test-Path $icon) { $game.Icon = $PlayniteApi.Database.AddFile($icon, $game.Id) }

    if ($isNew) {
        $PlayniteApi.Database.Games.Add($game)
    } else {
        $PlayniteApi.Database.Games.Update($game)
    }
}

# Every entry that runs the collection's exe: filled from its manifest when its build differs (or always, when forced).
function Update-CollectionEntries([bool]$force)
{
    $updated = 0
    foreach ($game in @($PlayniteApi.Database.Games)) {
        $exe = Get-CollectionExe $game
        if ($null -eq $exe) {
            continue
        }
        $meta = Read-Manifest $exe
        if ($null -eq $meta -or (-not $force -and $game.Version -eq $meta.version)) {
            continue
        }
        Set-CollectionDetails $game $exe $meta $false
        $updated++
    }
    return $updated
}

function AddMarioPartyCollection()
{
    param($scriptMainMenuItemActionArgs)
    $exe = $PlayniteApi.Dialogs.SelectFile("Mario Party Collection|$script:ExeName")
    if ([string]::IsNullOrEmpty($exe)) {
        return
    }
    $exe = [System.IO.Path]::GetFullPath($exe)
    $meta = Read-Manifest $exe
    if ($null -eq $meta) {
        $PlayniteApi.Dialogs.ShowErrorMessage("No Playnite\game.json beside the exe: pick the collection's own $script:ExeName.", "Mario Party N64 Collection")
        return
    }
    $existing = @($PlayniteApi.Database.Games | Where-Object { (Get-CollectionExe $_) -eq $exe })
    if ($existing.Count -gt 0) {
        foreach ($game in $existing) {
            Set-CollectionDetails $game $exe $meta $false
        }
        $PlayniteApi.Dialogs.ShowMessage("Mario Party N64 Collection's details were updated ($($meta.version)).", "Mario Party N64 Collection")
    } else {
        $game = New-Object Playnite.SDK.Models.Game $meta.name
        Set-CollectionDetails $game $exe $meta $true
        $PlayniteApi.Dialogs.ShowMessage("Mario Party N64 Collection was added to your library.", "Mario Party N64 Collection")
    }
}
