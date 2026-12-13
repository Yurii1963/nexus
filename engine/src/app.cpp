#include "nx/app.h"

#include <algorithm>
#include <chrono>
#include <cstring>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#endif

namespace nx {

#ifdef _WIN32
namespace {
struct WinState { Input* in; bool quit = false; int scale = 1; int fw = 0, fh = 0; };
LRESULT CALLBACK proc(HWND h, UINT m, WPARAM w, LPARAM l) {
    auto* s = reinterpret_cast<WinState*>(GetWindowLongPtrW(h, GWLP_USERDATA));
    if (s) {
        switch (m) {
            case WM_CLOSE: s->quit = true; return 0;
            case WM_KEYDOWN: case WM_SYSKEYDOWN: if (w < 256) { if (!s->in->down[w]) s->in->pressedNow[w] = true; s->in->down[w] = true; } return 0;
            case WM_KEYUP: case WM_SYSKEYUP: if (w < 256) s->in->down[w] = false; return 0;
            case WM_MOUSEMOVE: { RECT rc; GetClientRect(h, &rc); const int cw = std::max<LONG>(1, rc.right), ch = std::max<LONG>(1, rc.bottom);
                s->in->mouseX = int(short(LOWORD(l))) * s->fw / cw; s->in->mouseY = int(short(HIWORD(l))) * s->fh / ch; return 0; }
            case WM_LBUTTONDOWN: s->in->mouseDown[0] = true; return 0; case WM_LBUTTONUP: s->in->mouseDown[0] = false; return 0;
            case WM_RBUTTONDOWN: s->in->mouseDown[1] = true; return 0; case WM_RBUTTONUP: s->in->mouseDown[1] = false; return 0;
            case WM_KILLFOCUS: std::memset(s->in->down, 0, sizeof(s->in->down)); return 0;
        }
    }
    return DefWindowProcW(h, m, w, l);
}
}  // namespace
#endif

int runApp(const AppConfig& cfg, const std::function<void(float, const Input&)>& update, const std::function<void(Image&)>& draw) {
    Input input;
    Image frame(cfg.width, cfg.height, {0, 0, 0, 255});
    int steps = 0, frames = 0;
    using clk = std::chrono::steady_clock;

#ifdef _WIN32
    WinState st{&input, false, std::max(1, cfg.windowScale), cfg.width, cfg.height};
    HINSTANCE inst = GetModuleHandleW(nullptr);
    WNDCLASSW wc{}; wc.lpfnWndProc = proc; wc.hInstance = inst; wc.lpszClassName = L"NexusEngineWindow"; wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    RegisterClassW(&wc);
    RECT r{0, 0, cfg.width * st.scale, cfg.height * st.scale};
    AdjustWindowRect(&r, WS_OVERLAPPEDWINDOW, FALSE);
    const int wl = MultiByteToWideChar(CP_UTF8, 0, cfg.title.c_str(), -1, nullptr, 0);
    std::wstring title(std::size_t(std::max(1, wl)), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, cfg.title.c_str(), -1, title.data(), wl);
    HWND hw = CreateWindowW(wc.lpszClassName, title.c_str(), WS_OVERLAPPEDWINDOW | WS_VISIBLE, CW_USEDEFAULT, CW_USEDEFAULT, r.right - r.left, r.bottom - r.top, nullptr, nullptr, inst, nullptr);
    if (hw) SetWindowLongPtrW(hw, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(&st));
    std::vector<std::uint32_t> bgra(std::size_t(cfg.width) * cfg.height);
#else
    const bool hw = false; (void)hw;
#endif

#ifdef _WIN32
    if (!hw && cfg.maxFrames <= 0) return 0;           // окно не открылось и лимита кадров нет — бесконечно крутиться незачем
#endif
    auto last = clk::now();
    float acc = 0;
    for (;;) {
#ifdef _WIN32
        if (hw) {
            MSG msg;
            while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) { TranslateMessage(&msg); DispatchMessageW(&msg); }
            if (st.quit) break;
        }
#endif
        const auto now = clk::now();
        float dt = std::chrono::duration<float>(now - last).count();
        last = now;
        dt = std::min(dt, 0.25f);                      // после паузы не пытаемся «догнать» сотни шагов
#ifdef _WIN32
        const bool windowed = hw != nullptr;
#else
        const bool windowed = false;
#endif
        if (!windowed) dt = cfg.fixedStep;             // без окна — детерминированное время
        acc += dt;
        bool first = true;
        while (acc >= cfg.fixedStep) {
            update(cfg.fixedStep, input);
            if (first) { std::memset(input.pressedNow, 0, sizeof(input.pressedNow)); first = false; }
            acc -= cfg.fixedStep; ++steps;
        }
        draw(frame);
        ++frames;
#ifdef _WIN32
        if (hw) {
            for (std::size_t i = 0; i < bgra.size(); ++i) { const auto* p = &frame.px[i * 4]; bgra[i] = (std::uint32_t(p[0]) << 16) | (std::uint32_t(p[1]) << 8) | p[2]; }
            BITMAPINFO bi{}; bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER); bi.bmiHeader.biWidth = cfg.width; bi.bmiHeader.biHeight = -cfg.height; bi.bmiHeader.biPlanes = 1; bi.bmiHeader.biBitCount = 32; bi.bmiHeader.biCompression = BI_RGB;
            HDC dc = GetDC(hw); RECT rc; GetClientRect(hw, &rc);
            SetStretchBltMode(dc, COLORONCOLOR);
            StretchDIBits(dc, 0, 0, rc.right, rc.bottom, 0, 0, cfg.width, cfg.height, bgra.data(), &bi, DIB_RGB_COLORS, SRCCOPY);
            ReleaseDC(hw, dc);
            Sleep(1);
        }
#endif
        if (cfg.maxFrames > 0 && frames >= cfg.maxFrames) break;
    }
#ifdef _WIN32
    if (hw) DestroyWindow(hw);
#endif
    return steps;
}

}  // namespace nx
