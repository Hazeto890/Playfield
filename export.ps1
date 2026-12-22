# Run in Playnite: Menu > Extensions > Interactive SDK PowerShell
# Then:  . "C:\path\to\GameLauncher\export.ps1"
$out = Join-Path $PSScriptRoot 'library.tsv'
$api = $PlayniteApi
$lines = foreach ($g in $api.Database.Games | Sort-Object Name) {
    if (-not $g.IsInstalled -or $g.Hidden -or -not ($g.Platforms.Name -match 'Windows')) { continue }
    $a = $g.GameActions | Where-Object { $_.IsPlayAction -and $_.Type -eq 'File' } | Select-Object -First 1
    if ($a) {
        $a = $api.ExpandGameVariables($g, $a)
        $dir = $a.WorkingDir; if (-not $dir) { $dir = $g.InstallDirectory }
        $exe = $a.Path
        if (-not [IO.Path]::IsPathRooted($exe)) { $exe = Join-Path $dir $exe }
        $arg = $a.Arguments
    } else {
        $dir = ''; $arg = ''
        $exe = if ($g.Source.Name -eq 'Steam') { "steam://rungameid/$($g.GameId)" } else { "playnite://playnite/start/$($g.Id)" }
    }
    $art = foreach ($i in $g.CoverImage, $g.BackgroundImage) { if ($i -and $i -notmatch '^http') { $api.Database.GetFullFilePath($i) } else { '' } }
    $info = @($g.Developers.Name | Select-Object -First 1; $g.ReleaseDate.Year; ($g.Genres.Name -join ', ')) -ne $null -join '  •  '
    $desc = [Net.WebUtility]::HtmlDecode(("$($g.Description)" -replace '<[^>]+>', ' ')) -replace '\s+', ' '
    $time = "Played {0}h {1}m" -f [math]::Floor($g.Playtime / 3600), [math]::Floor($g.Playtime % 3600 / 60)
    (@($g.Name, $exe, $arg, $dir, $art[0], $art[1], $info, $desc, $time) | ForEach-Object { "$_" -replace '[\t\r\n]', ' ' }) -join "`t"
}
$lines | Set-Content $out -Encoding UTF8
"Exported $(@($lines).Count) games to $out"
