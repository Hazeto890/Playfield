// Now-playing info (same source as the Windows volume popup) and master volume.
#include <mmdeviceapi.h>
#include <endpointvolume.h>
static float volume(float delta) {
    IMMDeviceEnumerator* en = 0; IMMDevice* dev = 0; IAudioEndpointVolume* v = 0; float level = 0;
    if (SUCCEEDED(CoCreateInstance(__uuidof(MMDeviceEnumerator), 0, CLSCTX_ALL, __uuidof(IMMDeviceEnumerator), (void**)&en)) &&
        SUCCEEDED(en->GetDefaultAudioEndpoint(eRender, eMultimedia, &dev)) &&
        SUCCEEDED(dev->Activate(__uuidof(IAudioEndpointVolume), CLSCTX_ALL, 0, (void**)&v))) {
        v->GetMasterVolumeLevelScalar(&level);
        if (delta) { level = std::max(0.f, std::min(1.f, level + delta)); v->SetMasterVolumeLevelScalar(level, 0); }
    }
    drop(v); drop(dev); drop(en); return level;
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
$last = ''
while (Get-Process -Id $parent -ErrorAction SilentlyContinue) {
  $title = ''; $artist = ''
  try {
    $s = $m.GetCurrentSession()
    if ($s) {
      $p = wait ($s.TryGetMediaPropertiesAsync()) ([Windows.Media.Control.GlobalSystemMediaTransportControlsSessionMediaProperties])
      $title = $p.Title; $artist = $p.Artist
      if ("$title$artist" -ne $last -and $p.Thumbnail) {
        $st = wait ($p.Thumbnail.OpenReadAsync()) ([Windows.Storage.Streams.IRandomAccessStreamWithContentType])
        $f = [IO.File]::Create("$dir\media.img"); [System.IO.WindowsRuntimeStreamExtensions]::AsStreamForRead($st).CopyTo($f); $f.Close()
        $last = "$title$artist"
      }
    }
  } catch {}
  [IO.File]::WriteAllText("$dir\media.txt", "$title`n$artist`n")
  Start-Sleep -Milliseconds 1500
}
)PS";
static HANDLE mediaProc;
static wstring mediaTitle, mediaArtist;
// Runs only while the main menu is open.
static void mediaUpdate(bool open) {
    wstring dir = data() + L"cache";
    if (!open) { if (mediaProc) { TerminateProcess(mediaProc, 0); CloseHandle(mediaProc); mediaProc = 0; } return; }
    if (!mediaProc) {
        CreateDirectoryW(dir.c_str(), 0);
        HANDLE h = CreateFileW((dir + L"\\media.ps1").c_str(), GENERIC_WRITE, 0, 0, CREATE_ALWAYS, 0, 0); DWORD n;
        if (h != INVALID_HANDLE_VALUE) { WriteFile(h, mediaScript, (DWORD)strlen(mediaScript), &n, 0); CloseHandle(h); }
        DeleteFileW((dir + L"\\media.txt").c_str()); DeleteFileW((dir + L"\\media.img").c_str());
        wstring args = L"-NoProfile -ExecutionPolicy Bypass -WindowStyle Hidden -File \"" + dir + L"\\media.ps1\" \"" + dir + L"\" " + std::to_wstring(GetCurrentProcessId());
        SHELLEXECUTEINFOW e{sizeof e};
        e.fMask = SEE_MASK_NOCLOSEPROCESS; e.lpFile = L"powershell.exe"; e.lpParameters = args.c_str(); e.nShow = SW_HIDE;
        if (ShellExecuteExW(&e)) mediaProc = e.hProcess;
    }
    static ULONGLONG at; if (GetTickCount64() - at < 500) return;
    at = GetTickCount64();
    HANDLE h = CreateFileW((dir + L"\\media.txt").c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, 0, OPEN_EXISTING, 0, 0);
    char t[1024] = {}; DWORD n = 0; wchar_t w[1024] = {};
    if (h != INVALID_HANDLE_VALUE) { ReadFile(h, t, 1023, &n, 0); CloseHandle(h); MultiByteToWideChar(CP_UTF8, 0, t, n, w, 1023); }
    wstring all = w; size_t a = all.find(L'\n'), b = a == wstring::npos ? a : all.find(L'\n', a + 1);
    if (b == wstring::npos) return;
    wstring title = all.substr(0, a), artist = all.substr(a + 1, b - a - 1);
    if (title != mediaTitle || artist != mediaArtist) { mediaTitle = title; mediaArtist = artist; drop(covers[950000]); covers.erase(950000); redraw(); }
    if (!busy && rt && !covers.count(950000) && !title.empty() && GetFileAttributesW((dir + L"\\media.img").c_str()) != INVALID_FILE_ATTRIBUTES)
        request(950000, dir + L"\\media.img", 480, 0);
}
