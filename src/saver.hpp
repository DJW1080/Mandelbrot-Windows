#pragma once

#include "renderer.hpp"

#include <chrono>

namespace mb {

using Clock = std::chrono::steady_clock;
inline constexpr auto frameInterval = std::chrono::microseconds(33333);

// A view owns a private graphics context and either a dialog control, an
// embedded preview or a borderless monitor window. All live on the UI thread.
class Canvas {
public:
    static bool registerClass();
    explicit Canvas(HWND window, bool fullscreen = false);
    ~Canvas();
    Canvas(const Canvas&) = delete;
    Canvas& operator=(const Canvas&) = delete;

    HWND window() const { return window_; }
    bool stopped() const { return !window_ || closing_; }
    void draw(double elapsed, const Settings& settings);
    std::wstring device() const;

private:
    static LRESULT CALLBACK procedure(HWND, UINT, WPARAM, LPARAM);
    HWND window_;
    bool fullscreen_;
    bool closing_ = false;
    bool dirty_ = true;
    POINT origin_{};
    Clock::time_point opened_ = Clock::now();
    std::unique_ptr<Renderer> renderer_;
    Settings lastSettings_{};
    double lastElapsed_ = -1;
};

// A null host means a full-screen session across all monitors.
void runSaver(HWND host, const Settings& settings);
int configure(HWND owner, Settings settings, bool unreadable);
LSTATUS saveSettings(const Settings& settings);
} // namespace mb
