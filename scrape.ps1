param([string]$Name, [string]$Data, [string]$Dir)
Add-Type -AssemblyName System.Windows.Forms, System.Drawing
[Net.ServicePointManager]::SecurityProtocol = 'Tls12'
$keyFile = Join-Path $Data 'keys.json'
$keys = if (Test-Path $keyFile) { Get-Content $keyFile -Raw | ConvertFrom-Json } else { [pscustomobject]@{ sgdb = ''; id = ''; secret = '' } }
$f = New-Object Windows.Forms.Form -Property @{ Text = "Metadata - $Name"; Width = 1000; Height = 720; TopMost = $true; StartPosition = 'CenterScreen' }
function add($type, $x, $y, $w, $text) { $c = New-Object "Windows.Forms.$type" -Property @{ Left = $x; Top = $y; Width = $w; Text = $text }; $f.Controls.Add($c); $c }
$null = add Label 10 14 90 'SteamGridDB key'; $sk = add TextBox 100 10 180 $keys.sgdb; $sk.UseSystemPasswordChar = $true
$null = add Label 290 14 80 'IGDB ID'; $ci = add TextBox 370 10 180 $keys.id
$null = add Label 560 14 80 'IGDB secret'; $cs = add TextBox 640 10 180 $keys.secret; $cs.UseSystemPasswordChar = $true
$null = add Label 10 48 90 'Keyword'; $q = add TextBox 100 44 450 $Name; $search = add Button 560 43 100 'Search'
$null = add Label 10 82 90 'SteamGridDB'; $games = add ComboBox 100 78 450 ''
$null = add Label 10 116 90 'IGDB'; $igdb = add ComboBox 100 112 450 ''; $info = add Button 560 111 160 'Apply IGDB details'
$null = add Label 10 150 90 'Image type'; $type = add ComboBox 100 146 200 ''
$type.Items.AddRange(@('Cover vertical', 'Cover horizontal', 'Background', 'Logo', 'Icon'))
$load = add Button 310 145 100 'Show images'; $use = add Button 420 145 130 'Use selected'; $status = add Label 560 150 420 ''
foreach ($c in $games, $igdb, $type) { $c.DropDownStyle = 'DropDownList' }
$type.SelectedIndex = 0
$view = add ListView 10 180 965 ''; $view.Height = 490
$thumbs = New-Object Windows.Forms.ImageList -Property @{ ImageSize = '200,200'; ColorDepth = 'Depth32Bit' }
$view.LargeImageList = $thumbs
$script:found = @(); $script:sg = @(); $script:token = ''; $script:out = @{}
function save { if ($script:out.Count) { $script:out.GetEnumerator() | ForEach-Object { "$($_.Key)`t$($_.Value)" } | Set-Content (Join-Path $Data 'scrape_result.tsv') -Encoding UTF8 } }
function sgdb($path) { (Invoke-RestMethod "https://www.steamgriddb.com/api/v2/$path" -Headers @{ Authorization = "Bearer $($sk.Text)" }).data }
function run($what, $block) { $status.Text = "$what..."; $f.Refresh(); try { & $block; $status.Text = "$what done" } catch { $status.Text = "$_" } }
$search.Add_Click({ run 'Search' {
    @{ sgdb = $sk.Text; id = $ci.Text; secret = $cs.Text } | ConvertTo-Json | Set-Content $keyFile
    $games.Items.Clear(); $igdb.Items.Clear()
    if ($sk.Text) {
        $script:sg = @(sgdb "search/autocomplete/$([uri]::EscapeDataString($q.Text))")
        foreach ($g in $script:sg) { $null = $games.Items.Add($g.name) }
        if ($games.Items.Count) { $games.SelectedIndex = 0 }
    }
    if ($ci.Text -and $cs.Text) {
        $script:token = (Invoke-RestMethod "https://id.twitch.tv/oauth2/token?client_id=$($ci.Text)&client_secret=$($cs.Text)&grant_type=client_credentials" -Method Post).access_token
        $body = "search `"$($q.Text -replace '"','')`"; fields name,summary,genres.name,platforms.name,first_release_date,involved_companies.developer,involved_companies.publisher,involved_companies.company.name,artworks.image_id,screenshots.image_id; limit 15;"
        $script:found = @(Invoke-RestMethod 'https://api.igdb.com/v4/games' -Method Post -Body $body -Headers @{ 'Client-ID' = $ci.Text; Authorization = "Bearer $script:token" } | ForEach-Object { $_ })
        foreach ($g in $script:found) { $null = $igdb.Items.Add($g.name) }
        if ($igdb.Items.Count) { $igdb.SelectedIndex = 0 }
    }
} })
$info.Add_Click({ run 'Details' {
    $g = $script:found[$igdb.SelectedIndex]
    $v = @{ description = $g.summary; genres = $g.genres.name -join ', '; platform = $g.platforms.name -join ', '
        developer = @($g.involved_companies | Where-Object developer).company.name -join ', '
        publisher = @($g.involved_companies | Where-Object publisher).company.name -join ', ' }
    if ($g.first_release_date) { $v.date = [DateTimeOffset]::FromUnixTimeSeconds($g.first_release_date).ToString('yyyy-MM-dd') }
    foreach ($k in @($v.Keys)) { if ($v[$k]) { $script:out[$k] = $v[$k] -replace '[\t\r\n]+', ' ' } }
    save
} })
$load.Add_Click({ run 'Images' {
    $view.Items.Clear(); $thumbs.Images.Clear()
    $list = @()
    if ($type.Text -eq 'Background' -and $igdb.SelectedIndex -ge 0) {
        $g = $script:found[$igdb.SelectedIndex]
        $list += @(@($g.artworks) + @($g.screenshots) | Where-Object { $_ } | ForEach-Object { @{ url = "https://images.igdb.com/igdb/image/upload/t_1080p/$($_.image_id).jpg"; thumb = "https://images.igdb.com/igdb/image/upload/t_screenshot_med/$($_.image_id).jpg" } })
    }
    if ($games.SelectedIndex -ge 0) {
        $id = $script:sg[$games.SelectedIndex].id
        $query = @{ 'Cover vertical' = "grids/game/$($id)?dimensions=600x900&mimes=image/png,image/jpeg"; 'Cover horizontal' = "grids/game/$($id)?dimensions=920x430,460x215&mimes=image/png,image/jpeg"
            'Background' = "heroes/game/$($id)?mimes=image/png,image/jpeg"; 'Logo' = "logos/game/$($id)?mimes=image/png"; 'Icon' = "icons/game/$($id)?mimes=image/png" }[$type.Text]
        $list += @(sgdb "$query&types=static")
    }
    foreach ($item in $list | Select-Object -First 30) {
        try {
            $stream = New-Object IO.MemoryStream(, (New-Object Net.WebClient).DownloadData($item.thumb))
            $img = [Drawing.Image]::FromStream($stream)
            $box = New-Object Drawing.Bitmap 200, 200
            $s = [Math]::Min(200 / $img.Width, 200 / $img.Height)
            $draw = [Drawing.Graphics]::FromImage($box)
            $draw.DrawImage($img, 0, 0, [int]($img.Width * $s), [int]($img.Height * $s)); $draw.Dispose(); $img.Dispose()
            $thumbs.Images.Add($box)
            $row = $view.Items.Add('', $thumbs.Images.Count - 1); $row.Tag = $item.url
            [Windows.Forms.Application]::DoEvents()
        } catch { }
    }
} })
$use.Add_Click({ run 'Download' {
    if (-not $view.SelectedItems.Count) { throw 'Select an image first' }
    $url = $view.SelectedItems[0].Tag
    $key = @('cover', 'coverwide', 'background', 'logo', 'icon')[$type.SelectedIndex]
    New-Item -ItemType Directory -Force (Join-Path $Data "art\$Dir") | Out-Null
    $rel = "art\$Dir\$key-$(Get-Date -Format yyyyMMddHHmmss)$([IO.Path]::GetExtension(([uri]$url).AbsolutePath))"
    (New-Object Net.WebClient).DownloadFile($url, (Join-Path $Data $rel))
    $script:out[$key] = $rel
    save
} })
$null = $f.ShowDialog()
