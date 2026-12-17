#include "renderer.hpp"

#include <GL/gl.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <cstring>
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

mb::View viewAt(double time, const mb::Settings& settings, int w = width, int h = height) {
    return mb::fitView(mb::sample(time, settings), w, h);
}

Image readImage(int w, int h) {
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

Image image(mb::Renderer& renderer, const mb::View& view, const mb::Settings& settings,
            int w = width, int h = height) {
    for (int i = 0; i < 16; ++i) {
        renderer.draw(w, h, view, settings);
        if (renderer.settled()) return readImage(w, h);
    }
    throw std::runtime_error("Paused view never finished refining");
}

void testDeepZoom(mb::Renderer& renderer) {
    mb::Settings settings;
    settings.place = 7; // Googol spiral
    const auto start = viewAt(0, settings);
    check(start.real + start.span == start.real, "Expected a sub-double-precision span");
    const auto first = image(renderer, start, settings);
    constexpr double endTime = mb::regionSeconds - 0.1;
    const auto end = viewAt(endTime, settings);

    // Capture a later frame without disturbing the visible one.
    const auto still = renderer.still(width, height, end, settings);
    check(renderer.settled() && readImage(width, height) == first, "Still replaced the preview");
    const auto last = image(renderer, end, settings);
    check(last != first, "Deep zoom remained stationary");
    check(still.size() == last.size() * sizeof(Pixel) &&
          std::memcmp(still.data(), last.data(), still.size()) == 0,
          "Still differs from the fully refined preview");

    settings.cycleColours = true;
    const auto cycled = image(renderer, viewAt(endTime, settings), settings);
    check(cycled != last, "Changing only palette phase kept the old colours");

    // Keep drawing through the dissolve, then pause in the next region.
    for (double t : {0.0, 0.4, 0.8, 1.2})
        renderer.draw(width, height, viewAt(mb::regionSeconds + t, settings), settings);
    const auto next = image(renderer, viewAt(mb::regionSeconds + 2.0, settings), settings);
    check(next != cycled, "Region transition kept the outgoing image");
}

void testRenderer(HWND window) {
    mb::Renderer renderer(window);
    std::wcout << L"OpenGL renderer: " << renderer.name() << std::endl;
    std::set<Image> themes;
    Pixel interior{};
    for (int i = 0; i < static_cast<int>(mb::palettes.size()); ++i) {
        const mb::Settings settings{i, 3};
        const auto pixels = image(renderer, viewAt(0, settings), settings);
        check(themes.insert(pixels).second, "Two palettes produced the same image");
        const auto centre = pixels[pixels.size() / 2]; // c = -0.55 + 0i
        if (i == 0) interior = centre;
        check(centre == interior && centre[2] < 20, "Unexpected Mandelbrot interior");
    }

    std::set<Image> regions;
    for (int i = 0; i < static_cast<int>(mb::regions.size()); ++i) {
        mb::Settings settings;
        settings.place = i;
        const auto first = image(renderer, viewAt(0, settings), settings);
        check(regions.insert(first).second, "Two regions produced the same image");
        check(image(renderer, viewAt(mb::regionSeconds / 2, settings), settings) != first,
              "Region did not move while zooming");
    }
    testDeepZoom(renderer);

    // On the real axis just outside the cardioid cusp, these views escape
    // one step before, exactly at, and one step past the Eco iteration limit.
    const mb::Settings eco{0, 0};
    int offset = -1;
    for (double time : {47.30328, 47.30334, 47.30341}) {
        // Preserve the original test coordinates independently of the tour.
        const mb::View view{0, -0.55, 0, 3.6 * std::pow(1.6 / 3.6, (time - 40) / 40), 1, 0};
        const int limit = mb::iterationLimit(0, view.span);
        const double c = view.real + 25 * (view.span / width);
        double z = 0;
        int step = 0;
        while (z <= 256 && step <= limit) {
            z = z * z + c;
            ++step;
        }
        check(z > 256 && step == limit + offset, "Escape boundary test point changed");
        const auto pixels = image(renderer, view, eco);
        check((pixels[pixels.size() / 2 + 25] == interior) == (step > limit),
              "Wrong colour at the escape iteration limit");
        ++offset;
    }

    // Inspect the image used for the very first presentation on each resize.
    // It may be a quick preview or a complete detail image on a faster GPU.
    const auto original = image(renderer, viewAt(0, eco), eco);
    for (int h : {288, 512, 288}) {
        check(MoveWindow(window, 0, 0, 512, h, FALSE), "Cannot resize test window");
        const auto view = viewAt(0, eco, 512, h);
        renderer.draw(512, h, view, eco);
        GLint tw = 0, th = 0;
        glGetTexLevelParameteriv(GL_TEXTURE_2D, 0, GL_TEXTURE_WIDTH, &tw);
        glGetTexLevelParameteriv(GL_TEXTURE_2D, 0, GL_TEXTURE_HEIGHT, &th);
        check(tw > 0 && th > 0 && std::abs(th * 512 - tw * h) < 512,
              "First resize presentation reused the wrong aspect ratio");
        image(renderer, view, eco, 512, h);
    }
    check(MoveWindow(window, 0, 0, width, height, FALSE), "Cannot shrink test window");
    check(image(renderer, viewAt(0, eco), eco) == original, "Image changed after resizing back");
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
