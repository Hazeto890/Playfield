# Time-to-beat extension. Writes "main,extras,complete" (seconds) to $Out.
# If HowLongToBeat changes its site, $api below is the first thing to update.
param([string]$Name, [string]$Out)
$ErrorActionPreference = 'Stop'
$api = 'https://howlongtobeat.com/api/search/site'
[Net.ServicePointManager]::SecurityProtocol = [Net.SecurityProtocolType]::Tls12
function call($url, $headers, $body) {
    $r = [Net.HttpWebRequest]::Create($url)
    $r.UserAgent = 'Mozilla/5.0 (Windows NT 10.0; Win64; x64) AppleWebKit/537.36 (KHTML, like Gecko) Chrome/140.0 Safari/537.36'
    $r.Referer = 'https://howlongtobeat.com/'; $r.Accept = '*/*'; $r.Timeout = 15000
    foreach ($k in $headers.Keys) { $r.Headers.Add($k, [string]$headers[$k]) }
    if ($body) {
        $r.Method = 'POST'; $r.ContentType = 'application/json'; $r.Headers.Add('Origin', 'https://howlongtobeat.com')
        $bytes = [Text.Encoding]::UTF8.GetBytes($body)
        $s = $r.GetRequestStream(); $s.Write($bytes, 0, $bytes.Length); $s.Close()
    }
    (New-Object IO.StreamReader($r.GetResponse().GetResponseStream())).ReadToEnd() | ConvertFrom-Json
}
try {
    $clean = ($Name -replace '[^\p{L}\p{Nd} ]', ' ' -replace '\s+', ' ').Trim()
    $auth = call "$api/init?t=$([DateTimeOffset]::UtcNow.ToUnixTimeMilliseconds())" @{} $null
    $headers = @{ 'x-auth-token' = $auth.token }
    $query = @{
        searchType = 'games'; searchTerms = @($clean -split ' '); searchPage = 1; size = 10; useCache = $true
        searchOptions = @{
            games = @{ userId = 0; platform = ''; sortCategory = 'popular'; rangeCategory = 'main'; rangeTime = @{ min = $null; max = $null }
                gameplay = @{ perspective = ''; flow = ''; genre = ''; difficulty = '' }; rangeYear = @{ min = ''; max = '' }; modifier = '' }
            users = @{ sortCategory = 'postcount' }; lists = @{ sortCategory = 'follows' }; filter = ''; sort = 0; randomizer = 0
        }
    }
    if ($auth.hpKey) { $headers['x-hp-key'] = $auth.hpKey; $headers['x-hp-val'] = $auth.hpVal; $query[[string]$auth.hpKey] = $auth.hpVal }
    $found = @((call $api $headers ($query | ConvertTo-Json -Depth 6 -Compress)).data)
    $hit = $found | Where-Object { ($_.game_name -replace '[^\p{L}\p{Nd}]', '') -eq ($Name -replace '[^\p{L}\p{Nd}]', '') } | Select-Object -First 1
    if (-not $hit) { $hit = $found | Select-Object -First 1 }
    $line = if ($hit) { "$([int]$hit.comp_main),$([int]$hit.comp_plus),$([int]$hit.comp_100)" } else { '0,0,0' }
    [IO.File]::WriteAllText($Out, $line)
} catch {
    [IO.File]::WriteAllText("$Out.log", "$_")
}
