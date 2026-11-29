# Mario Party N64 Collection: a Playnite script add-on (Playnite 9 and 10). Its one menu item, Extensions >
# "Add or update Mario Party N64 Collection", asks for "Mario Party Collection.exe" and fills the library entry from the
# collection's own manifest beside it (Playnite\game.json: name, genre, release date, features, description, cover,
# background, icon). Run again after updating the collection: the same entry (found by its exe) is updated, play time
# kept. Playnite has no metadata file of its own that it reads beside a game, hence the add-on.

function GetMainMenuItems()
{
    param($getMainMenuItemsArgs)
    $item = New-Object Playnite.SDK.Plugins.ScriptMainMenuItem
    $item.Description = "Add or update Mario Party N64 Collection"
    $item.FunctionName = "AddMarioPartyCollection"
    $item.MenuSection = "@"
    return $item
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

function AddMarioPartyCollection()
{
    param($scriptMainMenuItemActionArgs)
    $exe = $PlayniteApi.Dialogs.SelectFile("Mario Party Collection|Mario Party Collection.exe")
    if ([string]::IsNullOrEmpty($exe)) {
        return
    }
    $dir = Split-Path $exe
    $manifest = Join-Path $dir "Playnite\game.json"
    if (-not (Test-Path $manifest)) {
        $PlayniteApi.Dialogs.ShowErrorMessage("No Playnite\game.json beside the exe: pick the collection's own Mario Party Collection.exe.", "Mario Party N64 Collection")
        return
    }
    $meta = Get-Content $manifest -Raw -Encoding UTF8 | ConvertFrom-Json

    # The entry already made from this exe, or a new one.
    $game = $PlayniteApi.Database.Games | Where-Object {
        $_.GameActions | Where-Object { $_.Path -and ([System.IO.Path]::GetFullPath($_.Path) -eq [System.IO.Path]::GetFullPath($exe)) }
    } | Select-Object -First 1
    $isNew = $null -eq $game
    if ($isNew) {
        $game = New-Object Playnite.SDK.Models.Game $meta.name
    }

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

    # Pictures copied into Playnite's own files (they stay if the collection's folder moves); an update's old copies
    # removed first.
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
        $PlayniteApi.Dialogs.ShowMessage("Mario Party N64 Collection was added to your library.", "Mario Party N64 Collection")
    } else {
        $PlayniteApi.Database.Games.Update($game)
        $PlayniteApi.Dialogs.ShowMessage("Mario Party N64 Collection's details were updated (build $($meta.version)).", "Mario Party N64 Collection")
    }
}
