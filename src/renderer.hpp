#pragma once

#include "model.hpp"

#include <windows.h>

#include <memory>
#include <string>
#include <vector>

namespace mb {

// One private WGL context per CS_OWNDC window. Destroy before the window.
class Renderer {
public:
    explicit Renderer(HWND window);
    ~Renderer();

    // Keep drawing while paused until the exact full-resolution image is ready.
    void draw(int width, int height, const View& view, const Settings& settings);
    // Render a separate, fully sampled still, independent of the moving frame.
    std::vector<unsigned char> still(int width, int height, const View& view, const Settings& settings);
    bool settled() const;
    std::wstring name() const;

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

} // namespace mb
