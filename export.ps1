# Run in Playnite: Menu > Extensions > Interactive SDK PowerShell
# Then:  . "C:\path\to\GameLauncher\export.ps1"
$data = Join-Path $PSScriptRoot 'data'
New-Item -ItemType Directory -Force (Join-Path $data 'art') | Out-Null
$out = Join-Path $data 'library.tsv'
$api = $PlayniteApi
if (-not $api) { Write-Warning 'Not inside Playnite. Use Menu > Extensions > Interactive SDK PowerShell.'; return }
$total = 0; $notInstalled = 0; $hidden = 0; $notWindows = 0; $failed = 0; $firstError = ''
$lines = foreach ($g in $api.Database.Games | Sort-Object Name) {
    $total++
    if (-not $g.IsInstalled) { $notInstalled++; continue }
    if ($g.Hidden) { $hidden++; continue }
    # A game with no platform set counts as a Windows game.
    if ($g.Platforms -and -not ($g.Platforms.Name -match 'Windows')) { $notWindows++; continue }
    try {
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
    $art = foreach ($i in $g.CoverImage, $g.BackgroundImage) {
        $src = if ($i -and $i -notmatch '^http') { $api.Database.GetFullFilePath($i) }
        if ($src -and (Test-Path -LiteralPath $src)) {
            $name = [IO.Path]::GetFileName($src)
            Copy-Item -LiteralPath $src -Destination (Join-Path $data "art\$name") -Force
            "art\$name"
        } else { '' }
    }
    $info = @($g.Developers.Name | Select-Object -First 1; $g.ReleaseDate.Year; ($g.Genres.Name -join ', ')) -ne $null -join '  •  '
    $desc = [Net.WebUtility]::HtmlDecode(("$($g.Description)" -replace '<[^>]+>', ' ')) -replace '\s+', ' '
    $time = [string]$g.Playtime
    $last = if ($g.LastActivity) { [DateTimeOffset]::new($g.LastActivity).ToUnixTimeSeconds() } else { 0 }
    (@($g.Name, $exe, $arg, $dir, $art[0], $art[1], $info, $desc, $time, $last, ($g.Platforms.Name -join ', '), ($g.Genres.Name -join ', '), ($g.Developers.Name -join ', '), ($g.Publishers.Name -join ', '), "$($g.ReleaseDate)", ($g.AgeRatings.Name -join ', '), $g.CompletionStatus.Name, $(if ($g.InstallSize) { "{0:N1} GB" -f ($g.InstallSize / 1GB) }), '') | ForEach-Object { "$_" -replace '[\t\r\n]', ' ' }) -join "`t"
    } catch { $failed++; if (-not $firstError) { $firstError = "$($g.Name): $_ (line $($_.InvocationInfo.ScriptLineNumber))" } }
}
"Games in library: $total | skipped: $notInstalled not installed, $hidden hidden, $notWindows other platform, $failed failed"
if ($firstError) { "First error: $firstError" }
if (@($lines).Count -eq 0) { 'Exported 0 games; library.tsv was left unchanged.'; return }
$lines | Set-Content -LiteralPath $out -Encoding UTF8
"Exported $(@($lines).Count) games to $out"
