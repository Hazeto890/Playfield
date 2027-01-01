// Now-playing info (same source as the Windows volume popup) and master volume.
#include <mmdeviceapi.h>
#include <endpointvolume.h>
static float volume(float delta) {
    // The endpoint is re-read every couple of seconds: headphones, HDMI or a game can change the
    // default device, and the old one then accepts changes nobody hears.
    static IAudioEndpointVolume* v; static ULONGLONG at;
    for (int attempt = 0; attempt < 2; attempt++) {
        if (v && (attempt || GetTickCount64() - at > 2000)) drop(v);
        if (!v) {
            IMMDeviceEnumerator* en = 0; IMMDevice* dev = 0;
            if (SUCCEEDED(CoCreateInstance(__uuidof(MMDeviceEnumerator), 0, CLSCTX_ALL, __uuidof(IMMDeviceEnumerator), (void**)&en)) &&
                SUCCEEDED(en->GetDefaultAudioEndpoint(eRender, eMultimedia, &dev)))
                dev->Activate(__uuidof(IAudioEndpointVolume), CLSCTX_ALL, 0, (void**)&v);
            drop(dev); drop(en); at = GetTickCount64();
        }
        float level = 0;
        if (!v || FAILED(v->GetMasterVolumeLevelScalar(&level))) continue;
        if (delta) {
            level = std::max(0.f, std::min(1.f, level + delta));
            if (FAILED(v->SetMasterVolumeLevelScalar(level, 0))) continue;
            if (delta > 0) v->SetMute(FALSE, 0);              // turning it up also unmutes
        }
        return level;
    }
    return 0;
}
static void mediaKey(WORD vk) {
    INPUT in[2] = {}; in[0].type = in[1].type = INPUT_KEYBOARD; in[0].ki.wVk = in[1].ki.wVk = vk; in[1].ki.dwFlags = KEYEVENTF_KEYUP;
    SendInput(2, in, sizeof(INPUT));
}
static const char* mediaScript = R"PS(param($dir, $parent)
Add-Type -AssemblyName System.Runtime.WindowsRuntime
$as = ([System.WindowsRuntimeSystemExtensions].GetMethods() | ? { $_.Name -eq 'AsTask' -and $_.GetParameters().Count -eq 1 -and $_.GetParameters()[0].ParameterType.Name -eq 'IAsyncOperation`1' })[0]
function wait($op, $type) { $t = $as.MakeGenericMethod($type).Invoke($null, @($op)); $null = $t.Wait(3000); $t.Result }
$null = [Windows.Media.Control.GlobalSystemMediaTransportControlsSessionManager, Windows.Media.Control, ContentType=WindowsRuntime]
$null = [Windows.Storage.Streams.IRandomAccessStreamWithContentType, Windows.Storage.Streams, ContentType=WindowsRuntime]
$m = wait ([Windows.Media.Control.GlobalSystemMediaTransportControlsSessionManager]::RequestAsync()) ([Windows.Media.Control.GlobalSystemMediaTransportControlsSessionManager])
$null = [Windows.Storage.Streams.IRandomAccessStreamReference, Windows.Storage.Streams, ContentType=WindowsRuntime]
$null = [Windows.Storage.Streams.IInputStream, Windows.Storage.Streams, ContentType=WindowsRuntime]
$asRead = [System.IO.WindowsRuntimeStreamExtensions].GetMethod('AsStreamForRead', [type[]]@([Windows.Storage.Streams.IInputStream]))
$last = ''; $tick = 0; $title = ''; $artist = ''; $pos = 0; $end = 0
while (Get-Process -Id $parent -ErrorAction SilentlyContinue) {
  try {
    $s = $m.GetCurrentSession()
    if ($s) {
      $t = $s.GetTimelineProperties(); $sec = $t.Position.TotalSeconds; if ($s.GetPlaybackInfo().PlaybackStatus -eq 'Playing') { $sec += ([DateTimeOffset]::Now - $t.LastUpdatedTime).TotalSeconds }; $pos = [int][Math]::Min($sec, $t.EndTime.TotalSeconds); $playing = [int]($s.GetPlaybackInfo().PlaybackStatus -eq 'Playing'); $end = [int]$t.EndTime.TotalSeconds
      if (Test-Path "$dir\media.cmd") {
        $c = "$(Get-Content "$dir\media.cmd")"; Remove-Item "$dir\media.cmd"
        if ($c -eq 'play') { $null = wait ($s.TryTogglePlayPauseAsync()) ([bool]); $c = '' }
        elseif ($c -eq 'next') { $null = wait ($s.TrySkipNextAsync()) ([bool]); $c = '' }
        elseif ($c -eq 'prev') { $null = wait ($s.TrySkipPreviousAsync()) ([bool]); $c = '' }
        $d = [int]$c
        if ($d) { $null = wait ($s.TryChangePlaybackPositionAsync([long]([Math]::Max(0, $pos + $d)) * 10000000)) ([bool]) }
      }
      if ($tick % 5 -eq 0) {
        $p = wait ($s.TryGetMediaPropertiesAsync()) ([Windows.Media.Control.GlobalSystemMediaTransportControlsSessionMediaProperties])
        $title = $p.Title; $artist = $p.Artist
        if ("$title$artist" -ne $last -and $p.Thumbnail) {
          $st = wait ($p.Thumbnail.OpenReadAsync()) ([Windows.Storage.Streams.IRandomAccessStreamWithContentType])
          $f = [IO.File]::Create("$dir\media.img"); $asRead.Invoke($null, @($st)).CopyTo($f); $f.Close()
          if ((Get-Item "$dir\media.img").Length) { $last = "$title$artist" }
        }
      }
    } else { $title = ''; $artist = ''; $pos = 0; $end = 0 }
  } catch {}
  try { [IO.File]::WriteAllText("$dir\media.txt", "$title`n$artist`n$pos $end $playing`n") } catch {}
  $tick++; Start-Sleep -Milliseconds 300
}
)PS";
static HANDLE mediaProc;
static wstring mediaTitle, mediaArtist;
static int mediaPos, mediaEnd;
// Runs only while the main menu is open.
static void mediaUpdate(bool open) {
    wstring dir = data() + L"cache";
    if (!open) { if (mediaProc) { TerminateProcess(mediaProc, 0); CloseHandle(mediaProc); mediaProc = 0; } return; }
    if (!mediaProc) {
        CreateDirectoryW(dir.c_str(), 0);
        HANDLE h = CreateFileW((dir + L"\\media.ps1").c_str(), GENERIC_WRITE, 0, 0, CREATE_ALWAYS, 0, 0); DWORD n;
        if (h != INVALID_HANDLE_VALUE) { WriteFile(h, mediaScript, (DWORD)strlen(mediaScript), &n, 0); CloseHandle(h); }
        DeleteFileW((dir + L"\\media.txt").c_str()); DeleteFileW((dir + L"\\media.cmd").c_str());   // never replay an old command DeleteFileW((dir + L"\\media.img").c_str());
        wstring args = L"-NoProfile -ExecutionPolicy Bypass -WindowStyle Hidden -File \"" + dir + L"\\media.ps1\" \"" + dir + L"\" " + std::to_wstring(GetCurrentProcessId());
        wstring cmd = L"powershell.exe " + args;
        STARTUPINFOW si{sizeof si}; PROCESS_INFORMATION pi{};
        if (CreateProcessW(0, &cmd[0], 0, 0, FALSE, CREATE_NO_WINDOW, 0, 0, &si, &pi)) { CloseHandle(pi.hThread); mediaProc = pi.hProcess; }
    }
    static ULONGLONG at; if (GetTickCount64() - at < 500) return;
    at = GetTickCount64();
    HANDLE h = CreateFileW((dir + L"\\media.txt").c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, 0, OPEN_EXISTING, 0, 0);
    char t[1024] = {}; DWORD n = 0; wchar_t w[1024] = {};
    if (h != INVALID_HANDLE_VALUE) { ReadFile(h, t, 1023, &n, 0); CloseHandle(h); MultiByteToWideChar(CP_UTF8, 0, t, n, w, 1023); }
    wstring all = w; size_t a = all.find(L'\n'), b = a == wstring::npos ? a : all.find(L'\n', a + 1);
    if (b == wstring::npos) return;
    wstring title = all.substr(0, a), artist = all.substr(a + 1, b - a - 1);
    int p_ = mediaPos, e_ = mediaEnd; swscanf(all.c_str() + b + 1, L"%d %d %d", &mediaPos, &mediaEnd, &mediaPlaying); if (p_ != mediaPos || e_ != mediaEnd) redraw();
    if (title != mediaTitle || artist != mediaArtist) { mediaTitle = title; mediaArtist = artist; drop(covers[950000]); covers.erase(950000); redraw(); }
    if (!mediaLight && !busy && rt && !covers.count(950000) && !title.empty() && GetFileAttributesW((dir + L"\\media.img").c_str()) != INVALID_FILE_ATTRIBUTES)
        request(950000, dir + L"\\media.img", 480, 0);
}
static void mediaCommand(const std::string& t) {
    HANDLE h = CreateFileW((data() + L"cache\\media.cmd").c_str(), GENERIC_WRITE, 0, 0, CREATE_ALWAYS, 0, 0); DWORD n;
    if (h != INVALID_HANDLE_VALUE) { WriteFile(h, t.data(), (DWORD)t.size(), &n, 0); CloseHandle(h); }
}
static void mediaSeek(int seconds) { mediaCommand(std::to_string(seconds)); }
