#pragma once

#include "renderer.hpp"

#include <chrono>

namespace mb {

using Clock = std::chrono::steady_clock;
inline constexpr auto frameInterval = std::chrono::microseconds(33333);
struct FullscreenSession;

// A view owns a private graphics context and either a dialog control, an
// embedded preview or a borderless monitor window. All live on the UI thread.
class Canvas {
public:
    static bool registerClass();
    explicit Canvas(HWND window, FullscreenSession* fullscreen = nullptr);
    ~Canvas();
    Canvas(const Canvas&) = delete;
    Canvas& operator=(const Canvas&) = delete;

    HWND window() const { return window_; }
    bool stopped() const { return !window_ || closing_; }
    void draw(double elapsed, const Settings& settings);
    std::wstring device() const;
    std::vector<unsigned char> still(int width, int height, double elapsed, const Settings& settings);

private:
    static LRESULT CALLBACK procedure(HWND, UINT, WPARAM, LPARAM);
    HWND window_;
    FullscreenSession* fullscreen_;
    bool closing_ = false;
    bool dirty_ = true;
    std::unique_ptr<Renderer> renderer_;
    Settings lastSettings_{};
    double lastElapsed_ = -1;
};

// A null host means a full-screen session across all monitors.
const wchar_t* runSaver(HWND host, const Settings& settings, double startTime = initialElapsed);
int configure(HWND owner, Settings settings, bool unreadable);
LSTATUS saveSettings(const Settings& settings);
} // namespace mb
