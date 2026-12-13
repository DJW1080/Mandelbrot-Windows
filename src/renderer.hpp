#pragma once

#include "model.hpp"

#include <windows.h>

#include <memory>
#include <string>

namespace mb {

// One private WGL context per CS_OWNDC window. Destroy before the window.
class Renderer {
public:
    explicit Renderer(HWND window);
    ~Renderer();

    // Keep drawing while paused until the exact full-resolution image is ready.
    void draw(int width, int height, double elapsed, const Settings& settings);
    bool settled() const;
    std::wstring name() const;

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

} // namespace mb
