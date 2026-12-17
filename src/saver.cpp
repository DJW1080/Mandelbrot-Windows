#include "saver.hpp"
#include "resource.h"

#include <algorithm>
#include <stdexcept>
#include <vector>

namespace mb {
namespace {
constexpr wchar_t viewClass[] = TEXT(CANVAS_CLASS);

BOOL CALLBACK collectMonitor(HMONITOR monitor, HDC, LPRECT, LPARAM param) {
    auto& monitors = *reinterpret_cast<std::vector<RECT>*>(param);
    MONITORINFO info{sizeof info, {}, {}, 0};
    if (!GetMonitorInfoW(monitor, &info)) return FALSE;
    try {
        if (info.dwFlags & MONITORINFOF_PRIMARY)
            monitors.insert(monitors.begin(), info.rcMonitor);
        else
            monitors.push_back(info.rcMonitor);
        return TRUE;
    } catch (...) {
        return FALSE;
    }
}

std::vector<RECT> displays(HWND host) {
    std::vector<RECT> bounds;
    if (host) {
        RECT rect{};
        if (GetClientRect(host, &rect)) bounds.push_back(rect);
    } else if (!EnumDisplayMonitors(nullptr, nullptr, collectMonitor,
                                    reinterpret_cast<LPARAM>(&bounds)) || bounds.empty()) {
        throw std::runtime_error("Cannot find a display for Mandelbrot.");
    }
    return bounds;
}
} // namespace

// Full-screen windows share one launch, cursor baseline and exit decision.
// The settings canvas and Windows' embedded preview never join this session.
struct FullscreenSession {
    const wchar_t* reason = nullptr;
    bool checkDisplays = false;
    bool checkFocus = false;
    bool visible = false;
    bool haveOrigin = false;
    POINT origin{};
    Clock::time_point shown{};

    void firstFrame() {
        // Compiling shaders and starting additional displays can take longer
        // than the grace period. Discard motion queued during that work.
        shown = Clock::now();
        haveOrigin = GetCursorPos(&origin) != FALSE;
        visible = true;
    }

    double age() const {
        return std::chrono::duration<double>(Clock::now() - shown).count();
    }

    void motion() {
        POINT point{};
        if (!visible || !GetCursorPos(&point)) return;
        const double elapsed = age();
        if (!haveOrigin || elapsed < motionGraceSeconds) {
            origin = point;
            haveOrigin = true;
        } else if (motionDismisses(point.x - origin.x, point.y - origin.y, elapsed)) {
            reason = L"Mouse movement";
        }
    }
};

bool Canvas::registerClass() {
    WNDCLASSW wc{};
    wc.style = CS_OWNDC;
    wc.lpfnWndProc = procedure;
    wc.hInstance = GetModuleHandleW(nullptr);
    wc.hbrBackground = static_cast<HBRUSH>(GetStockObject(BLACK_BRUSH));
    wc.lpszClassName = viewClass;
    return RegisterClassW(&wc) != 0;
}

Canvas::Canvas(HWND window, FullscreenSession* fullscreen) : window_(window), fullscreen_(fullscreen) {
    if (!window_) throw std::runtime_error("Cannot create the Mandelbrot view.");
    SetWindowLongPtrW(window_, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(this));
}

Canvas::~Canvas() {
    if (window_) {
        renderer_.reset();
        SetWindowLongPtrW(window_, GWLP_USERDATA, 0);
        DestroyWindow(window_);
    }
}

LRESULT CALLBACK Canvas::procedure(HWND window, UINT message, WPARAM wp, LPARAM lp) {
    auto self = reinterpret_cast<Canvas*>(GetWindowLongPtrW(window, GWLP_USERDATA));
    if (!self) return DefWindowProcW(window, message, wp, lp);
    switch (message) {
    case WM_DESTROY:
        self->renderer_.reset();
        self->window_ = nullptr;
        SetWindowLongPtrW(window, GWLP_USERDATA, 0);
        return 0;
    case WM_CLOSE:
        self->closing_ = true;
        return 0;
    case WM_PAINT: {
        PAINTSTRUCT paint{};
        BeginPaint(window, &paint);
        EndPaint(window, &paint);
        self->dirty_ = true;
        return 0;
    }
    case WM_SIZE:
        self->dirty_ = true;
        return 0;
    case WM_SETCURSOR:
        SetCursor(self->fullscreen_ ? nullptr : LoadCursorW(nullptr, IDC_ARROW));
        return TRUE;
    }
    if (self->fullscreen_) {
        auto& session = *self->fullscreen_;
        switch (message) {
        case WM_ACTIVATEAPP:
            session.checkFocus = !wp;
            return 0;
        case WM_DISPLAYCHANGE:
            session.checkDisplays = true;
            return 0;
        case WM_KEYDOWN: case WM_SYSKEYDOWN:
            session.reason = L"Key press";
            return 0;
        case WM_LBUTTONDOWN: case WM_MBUTTONDOWN: case WM_RBUTTONDOWN: case WM_XBUTTONDOWN:
        case WM_MOUSEWHEEL: case WM_MOUSEHWHEEL: case WM_POINTERDOWN:
            session.reason = L"Click, touch or scroll";
            return 0;
        case WM_MOUSEMOVE:
            session.motion();
            return 0;
        }
    }
    return DefWindowProcW(window, message, wp, lp);
}

void Canvas::draw(double elapsed, const Settings& settings) {
    if (stopped() || !IsWindowVisible(window_)) return;
    if (!dirty_ && lastElapsed_ == elapsed && settings.palette == lastSettings_.palette &&
        settings.quality == lastSettings_.quality && settings.place == lastSettings_.place &&
        settings.cycleColours == lastSettings_.cycleColours && settings.repeat == lastSettings_.repeat &&
        renderer_ && renderer_->settled()) return;

    RECT rect{};
    if (!GetClientRect(window_, &rect) || !rect.right || !rect.bottom) return;
    if (!renderer_) renderer_ = std::make_unique<Renderer>(window_);
    const auto view = fitView(sample(elapsed, settings), rect.right, rect.bottom);
    renderer_->draw(rect.right, rect.bottom, view, settings);
    lastSettings_ = settings;
    lastElapsed_ = elapsed;
    dirty_ = false;
}

std::vector<unsigned char> Canvas::still(int width, int height, double elapsed, const Settings& settings) {
    if (!renderer_) throw std::runtime_error("The preview is not ready.");
    return renderer_->still(width, height, fitView(sample(elapsed, settings), width, height), settings);
}

std::wstring Canvas::device() const {
    return renderer_ ? renderer_->name() : std::wstring{};
}

const wchar_t* runSaver(HWND host, const Settings& settings, double startTime) {
    const auto bounds = displays(host);
    if (bounds.empty()) return L"Preview host closed";
    FullscreenSession session;
    std::vector<std::unique_ptr<Canvas>> windows;
    for (const auto& rect : bounds) {
        const auto handle = CreateWindowExW(host ? 0 : WS_EX_TOPMOST | WS_EX_TOOLWINDOW,
            viewClass, L"Mandelbrot", (host ? WS_CHILD : WS_POPUP) | WS_CLIPSIBLINGS | WS_CLIPCHILDREN,
            rect.left, rect.top, rect.right - rect.left, rect.bottom - rect.top,
            host, nullptr, GetModuleHandleW(nullptr), nullptr);
        if (!handle && host && !IsWindow(host)) return L"Preview host closed";
        windows.push_back(std::make_unique<Canvas>(handle, host ? nullptr : &session));
    }

    const HWND first = windows.front()->window();
    for (const auto& window : windows)
        ShowWindow(window->window(), !host && window->window() == first ? SW_SHOW : SW_SHOWNOACTIVATE);
    if (!host) {
        SetForegroundWindow(first);
        SetFocus(first);
        SetCursor(nullptr);
    }

    const auto start = Clock::now();
    auto next = start;
    for (;;) {
        MSG message;
        while (PeekMessageW(&message, nullptr, 0, 0, PM_REMOVE)) {
            if (message.message == WM_QUIT) {
                PostQuitMessage(static_cast<int>(message.wParam));
                return L"Application closed";
            }
            TranslateMessage(&message);
            DispatchMessageW(&message);
        }
        if (session.reason) return session.reason;
        for (const auto& window : windows)
            if (window->stopped()) return L"Window closed";

        // Windows can notify us during the transition into full screen.
        // Check the final state after processing the entire message queue.
        if (session.checkDisplays) {
            session.checkDisplays = false;
            const auto current = displays(nullptr);
            if (!std::is_permutation(bounds.begin(), bounds.end(), current.begin(), current.end(),
                    [](const RECT& a, const RECT& b) { return EqualRect(&a, &b) != FALSE; }))
                return L"Display layout changed";
        }
        if (session.checkFocus && session.visible && session.age() >= motionGraceSeconds) {
            const HWND active = GetForegroundWindow();
            if (std::none_of(windows.begin(), windows.end(),
                    [active](const auto& window) { return window->window() == active; }))
                return L"Another window took focus";
            session.checkFocus = false;
        }

        const auto now = Clock::now();
        if (now < next) {
            const auto ms = std::chrono::ceil<std::chrono::milliseconds>(next - now).count();
            MsgWaitForMultipleObjectsEx(0, nullptr, static_cast<DWORD>(ms), QS_ALLINPUT, MWMO_INPUTAVAILABLE);
            continue;
        }
        if (host) {
            RECT parent{}, child{};
            if (!GetClientRect(host, &parent) || !GetClientRect(first, &child)) return L"Preview host closed";
            if (parent.right != child.right || parent.bottom != child.bottom)
                SetWindowPos(first, nullptr, 0, 0, parent.right, parent.bottom, SWP_NOZORDER | SWP_NOACTIVATE);
        }
        const std::chrono::duration<double> elapsed = now - start;
        const double time = startTime + elapsed.count() * settings.speed;
        for (auto& window : windows) window->draw(time, settings);
        if (!host && !session.visible) session.firstFrame();
        next += frameInterval;
        if (next < now) next = now + frameInterval;
    }
}
} // namespace mb
