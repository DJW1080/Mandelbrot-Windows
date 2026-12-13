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

bool Canvas::registerClass() {
    WNDCLASSW wc{};
    wc.style = CS_OWNDC;
    wc.lpfnWndProc = procedure;
    wc.hInstance = GetModuleHandleW(nullptr);
    wc.hbrBackground = static_cast<HBRUSH>(GetStockObject(BLACK_BRUSH));
    wc.lpszClassName = viewClass;
    return RegisterClassW(&wc) != 0;
}

Canvas::Canvas(HWND window, bool fullscreen) : window_(window), fullscreen_(fullscreen) {
    if (!window_) throw std::runtime_error("Cannot create the Mandelbrot view.");
    SetWindowLongPtrW(window_, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(this));
    if (fullscreen_) GetCursorPos(&origin_);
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
        switch (message) {
        case WM_ACTIVATEAPP:
            if (!wp) self->closing_ = true;
            return 0;
        case WM_DISPLAYCHANGE:
        case WM_KEYDOWN: case WM_SYSKEYDOWN:
        case WM_LBUTTONDOWN: case WM_MBUTTONDOWN: case WM_RBUTTONDOWN: case WM_XBUTTONDOWN:
        case WM_MOUSEWHEEL: case WM_MOUSEHWHEEL: case WM_POINTERDOWN:
            self->closing_ = true;
            return 0;
        case WM_MOUSEMOVE: {
            POINT point{};
            if (GetCursorPos(&point)) {
                const std::chrono::duration<double> age = Clock::now() - self->opened_;
                if (motionDismisses(point.x - self->origin_.x, point.y - self->origin_.y, age.count()))
                    self->closing_ = true;
                // Ignore the motion that launched the preview, but accumulate
                // subsequent small movements until they cross the threshold.
                if (age.count() < motionGraceSeconds) self->origin_ = point;
            }
            return 0;
        }
        }
    }
    return DefWindowProcW(window, message, wp, lp);
}

void Canvas::draw(double elapsed, const Settings& settings) {
    if (stopped() || !IsWindowVisible(window_)) return;
    if (!dirty_ && lastElapsed_ == elapsed && settings.palette == lastSettings_.palette &&
        settings.quality == lastSettings_.quality && renderer_ && renderer_->settled()) return;

    RECT rect{};
    if (!GetClientRect(window_, &rect) || !rect.right || !rect.bottom) return;
    if (!renderer_) renderer_ = std::make_unique<Renderer>(window_);
    renderer_->draw(rect.right, rect.bottom, elapsed, settings);
    lastSettings_ = settings;
    lastElapsed_ = elapsed;
    dirty_ = false;
}

std::wstring Canvas::device() const {
    return renderer_ ? renderer_->name() : std::wstring{};
}

void runSaver(HWND host, const Settings& settings) {
    const auto bounds = displays(host);
    if (bounds.empty()) return;
    std::vector<std::unique_ptr<Canvas>> windows;
    for (const auto& rect : bounds) {
        const auto handle = CreateWindowExW(host ? 0 : WS_EX_TOPMOST | WS_EX_TOOLWINDOW,
            viewClass, L"Mandelbrot", (host ? WS_CHILD : WS_POPUP) | WS_CLIPSIBLINGS | WS_CLIPCHILDREN,
            rect.left, rect.top, rect.right - rect.left, rect.bottom - rect.top,
            host, nullptr, GetModuleHandleW(nullptr), nullptr);
        if (!handle && host && !IsWindow(host)) return;
        windows.push_back(std::make_unique<Canvas>(handle, !host));
    }

    for (auto& window : windows) ShowWindow(window->window(), SW_SHOWNOACTIVATE);
    const HWND first = windows.front()->window();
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
                return;
            }
            TranslateMessage(&message);
            DispatchMessageW(&message);
        }
        for (const auto& window : windows) {
            if (window->stopped()) return;
        }

        const auto now = Clock::now();
        if (now < next) {
            const auto ms = std::chrono::ceil<std::chrono::milliseconds>(next - now).count();
            MsgWaitForMultipleObjectsEx(0, nullptr, static_cast<DWORD>(ms), QS_ALLINPUT, MWMO_INPUTAVAILABLE);
            continue;
        }
        if (host) {
            RECT parent{}, child{};
            if (!GetClientRect(host, &parent) || !GetClientRect(first, &child)) return;
            if (parent.right != child.right || parent.bottom != child.bottom)
                SetWindowPos(first, nullptr, 0, 0, parent.right, parent.bottom, SWP_NOZORDER | SWP_NOACTIVATE);
        }
        const std::chrono::duration<double> elapsed = now - start;
        const double time = initialElapsed + elapsed.count() * settings.speed;
        for (auto& window : windows) window->draw(time, settings);
        next += frameInterval;
        if (next < now) next = now + frameInterval;
    }
}
} // namespace mb
