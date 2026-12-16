#include "renderer.hpp"

#include <GL/gl.h>
#include <algorithm>
#include <array>
#include <cstdlib>
#include <iostream>
#include <set>
#include <stdexcept>
#include <vector>

namespace {
using Pixel = std::array<GLubyte, 4>;
using Image = std::vector<Pixel>;
constexpr int width = 97, height = 61;

void check(bool condition, const char* message) {
    if (!condition) throw std::runtime_error(message);
}

Image image(mb::Renderer& renderer, double time, mb::Settings settings,
            int w = width, int h = height) {
    for (int i = 0; i < 16; ++i) {
        renderer.draw(w, h, time, settings);
        if (renderer.settled()) break;
    }
    check(renderer.settled(), "Paused view never finished refining");

    // The presentation pass leaves the complete native texture bound. Read it
    // directly so this test also works in a hidden window after SwapBuffers.
    GLint tw = 0, th = 0;
    glGetTexLevelParameteriv(GL_TEXTURE_2D, 0, GL_TEXTURE_WIDTH, &tw);
    glGetTexLevelParameteriv(GL_TEXTURE_2D, 0, GL_TEXTURE_HEIGHT, &th);
    check(tw == w && th == h, "Unexpected detail texture size");
    Image pixels(w * h);
    glGetTexImage(GL_TEXTURE_2D, 0, GL_RGBA, GL_UNSIGNED_BYTE, pixels.data());
    check(glGetError() == GL_NO_ERROR, "Cannot read the rendered texture");
    std::array<bool, 256> red{};
    for (const auto& pixel : pixels) {
        check(pixel[3] == 255, "Incomplete or transparent detail image");
        red[pixel[0]] = true;
    }
    check(std::count(red.begin(), red.end(), true) > 16, "Missing fractal detail");
    return pixels;
}

void testRenderer(HWND window) {
    mb::Renderer renderer(window);
    std::wcout << L"OpenGL renderer: " << renderer.name() << std::endl;
    std::set<Image> themes;
    Pixel interior{};
    for (int i = 0; i < static_cast<int>(mb::palettes.size()); ++i) {
        const auto pixels = image(renderer, 42, {i, 3});
        check(themes.insert(pixels).second, "Two palettes produced the same image");
        const auto centre = pixels[pixels.size() / 2]; // c = -0.55 + 0i
        if (i == 0) interior = centre;
        check(centre == interior && centre[2] < 20, "Unexpected Mandelbrot interior");
    }

    std::set<Image> regions;
    for (double time : {2., 42., 82., 122.}) {
        check(regions.insert(image(renderer, time, {})).second, "Region jump kept the old view");
    }

    // On the real axis just outside the cardioid cusp, these views escape
    // one step before, exactly at, and one step past the Eco iteration limit.
    int offset = -1;
    for (double time : {47.30328, 47.30334, 47.30341}) {
        const auto view = mb::sample(time);
        const int limit = mb::iterationLimit(0, view.span);
        const double c = view.real + 25 * (view.span / width);
        double z = 0;
        int step = 0;
        while (z <= 256 && step <= limit) {
            z = z * z + c;
            ++step;
        }
        check(z > 256 && step == limit + offset, "Escape boundary test point changed");
        const auto pixels = image(renderer, time, {0, 0});
        check((pixels[pixels.size() / 2 + 25] == interior) == (step > limit),
              "Wrong colour at the escape iteration limit");
        ++offset;
    }

    // Inspect the image used for the very first presentation on each resize.
    // It may be a quick preview or a complete detail image on a faster GPU.
    const auto original = image(renderer, 42, {0, 0});
    for (int h : {288, 512, 288}) {
        check(MoveWindow(window, 0, 0, 512, h, FALSE), "Cannot resize test window");
        renderer.draw(512, h, 42, {0, 0});
        GLint tw = 0, th = 0;
        glGetTexLevelParameteriv(GL_TEXTURE_2D, 0, GL_TEXTURE_WIDTH, &tw);
        glGetTexLevelParameteriv(GL_TEXTURE_2D, 0, GL_TEXTURE_HEIGHT, &th);
        check(tw > 0 && th > 0 && std::abs(th * 512 - tw * h) < 512,
              "First resize presentation reused the wrong aspect ratio");
        image(renderer, 42, {0, 0}, 512, h);
    }
    check(MoveWindow(window, 0, 0, width, height, FALSE), "Cannot shrink test window");
    check(image(renderer, 42, {0, 0}) == original, "Image changed after resizing back");
}
} // namespace

int wmain() {
    WNDCLASSW wc{};
    wc.style = CS_OWNDC;
    wc.lpfnWndProc = DefWindowProcW;
    wc.hInstance = GetModuleHandleW(nullptr);
    wc.lpszClassName = L"MandelbrotRendererTest";
    HWND window = nullptr;
    try {
        check(RegisterClassW(&wc), "Cannot register test class");
        window = CreateWindowW(wc.lpszClassName, L"", WS_POPUP, 0, 0, width, height,
                               nullptr, nullptr, wc.hInstance, nullptr);
        check(window, "Cannot create test window");
        testRenderer(window);
        DestroyWindow(window);
        return 0;
    } catch (const std::exception& error) {
        if (window) DestroyWindow(window);
        std::cerr << "Renderer test failed: " << error.what() << '\n';
        return 1;
    }
}
