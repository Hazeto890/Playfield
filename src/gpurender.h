// BETA: draw with the GPU while the launcher itself is in front, never while a game is open or it is minimized.
// To remove: delete this file and every line in main.cpp marked BETA-GPU.
static int gpuRender;                          // setting, off by default
static ID2D1Factory* gpuFactory;               // its own factory, so releasing it frees the GPU device
static bool onGpu, gpuFailed;
static bool appRunning;                        // what was launched is an application, so no limit applies
static bool wantGpu() {
    if (!gpuRender || gpuFailed || IsIconic(win)) return false;
    if (appRunning && (running || state == LAUNCHING || state == PLAYING)) return true;
    return !running && !inOverlay() && state != LAUNCHING && state != PLAYING;
}
static void gpuRelease() {                     // call after the render target has been dropped
    if (gpuFactory) { gpuFactory->Release(); gpuFactory = nullptr; }
    if (onGpu && !IsIconic(win)) InvalidateRect(win, 0, FALSE);
    onGpu = false;
}
static void gpuTarget(ID2D1HwndRenderTarget** out, RECT rc) {
    if (SUCCEEDED(D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED, &gpuFactory)) &&
        SUCCEEDED(gpuFactory->CreateHwndRenderTarget(
            D2D1::RenderTargetProperties(D2D1_RENDER_TARGET_TYPE_HARDWARE, D2D1::PixelFormat(), 96, 96),
            // IMMEDIATELY: the main loop already waits for the compositor (DwmFlush), which also prevents tearing.
            D2D1::HwndRenderTargetProperties(win, D2D1::SizeU(rc.right, rc.bottom),
                (D2D1_PRESENT_OPTIONS)(D2D1_PRESENT_OPTIONS_RETAIN_CONTENTS | D2D1_PRESENT_OPTIONS_IMMEDIATELY)), out))) { onGpu = true; return; }
    gpuFailed = true; gpuRelease();            // fall back to software for this run
}
