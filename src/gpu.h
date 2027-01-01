// Graphics adapters, for the GPU setting and the task manager.
#include <dxgi.h>
struct Gpu { wstring name, tag; double vram; };
static std::vector<Gpu> gpus;
static int gpuChoice;                                  // 0 = the one with the most video memory
static const wchar_t* gpuNames[8] = {L"Auto (most VRAM)"};
static int listGpus() {
    HMODULE dll = LoadLibraryW(L"dxgi.dll");
    typedef HRESULT(WINAPI* Make)(REFIID, void**);
    const Make make = dll ? (Make)(void*)GetProcAddress(dll, "CreateDXGIFactory1") : nullptr;
    IDXGIFactory1* f = nullptr; IDXGIAdapter1* a = nullptr;
    if (make && SUCCEEDED(make(__uuidof(IDXGIFactory1), (void**)&f))) {
        for (UINT i = 0; gpus.size() < 7 && f->EnumAdapters1(i, &a) == S_OK; i++) {
            DXGI_ADAPTER_DESC1 d{};
            if (SUCCEEDED(a->GetDesc1(&d)) && !(d.VendorId == 0x1414 && d.DeviceId == 0x8c)) {      // skip the software adapter
                wchar_t tag[48]; swprintf(tag, 48, L"luid_0x%08X_0x%08X", (unsigned)d.AdapterLuid.HighPart, (unsigned)d.AdapterLuid.LowPart);
                gpus.push_back({d.Description, tag, (double)d.DedicatedVideoMemory});
            }
            a->Release();
        }
        f->Release();
    }
    for (size_t i = 0; i < gpus.size(); i++) gpuNames[i + 1] = gpus[i].name.c_str();
    return (int)gpus.size();
}
static Gpu gpuPick() {
    if (gpuChoice > 0 && gpuChoice <= (int)gpus.size()) return gpus[gpuChoice - 1];
    Gpu best{L"GPU", L"", 0};
    for (auto& g : gpus) if (best.tag.empty() || g.vram > best.vram) best = g;
    return best;
}
