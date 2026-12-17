#include "model.hpp"
#include "orbit.hpp"

#include <cmath>
#include <cstdlib>
#include <iostream>
#include <limits>
#include <string_view>

namespace {
using namespace mb;
constexpr int placeCount = static_cast<int>(regions.size());

// Keep checks enabled in Release builds.
void check(bool condition, const char* message) {
    if (!condition) {
        std::cerr << "Failed: " << message << '\n';
        std::exit(EXIT_FAILURE);
    }
}

bool near(double a, double b) {
    return std::abs(a - b) < 1e-12;
}

void testSettings() {
    const Settings defaults;
    check(valid(defaults) && defaults.speed == 1.0, "default settings");
    check(defaults.palette == gardenPalette && gardenPalette == 12, "default theme");
    check(defaults.place == 0 && !defaults.repeat && !defaults.cycleColours, "default tour");
    check(std::wstring_view(qualities[defaults.quality].name) == L"Ultra", "default quality");
    check(valid({12, 0, 0.01, placeCount - 1, true, true}) && valid({0, 3, 2.0}), "inclusive limits");
    check(!valid({-1, 0}) && !valid({13, 0}) && !valid({0, -1}) && !valid({0, 4}),
          "invalid preset indices");
    check(!valid({0, 0, 1.0, -1}) && !valid({0, 0, 1.0, placeCount}), "invalid place indices");
    for (double speed : {0.0, 0.0099, 2.001, std::numeric_limits<double>::infinity(),
                         std::numeric_limits<double>::quiet_NaN()}) {
        check(!valid({0, 0, speed}), "invalid speed");
    }
    check(positionToSpeed(0) == 0.01 && positionToSpeed(1) == 2.0, "speed endpoints");
    check(positionToSpeed(-0.1) == minSpeed && positionToSpeed(1.1) == maxSpeed, "speed clamp");
    check(near(positionToSpeed(0.5), std::sqrt(0.02)), "logarithmic midpoint");
    for (double speed : {0.01, 0.025, 0.1, 0.5, 1.0, 1.3, 2.0}) {
        check(near(positionToSpeed(speedToPosition(speed)), speed), "speed round trip");
    }
}

void testPresets() {
    check(palettes.size() == 13, "theme count");
    check(std::wstring_view(palettes[0].name) == L"Aurora" &&
          std::wstring_view(palettes[11].name) == L"Monochrome", "saved palette indices");
    for (std::size_t i = 0; i < palettes.size(); ++i) {
        for (float channel : palettes[i].stops) {
            check(channel >= 0 && channel <= 255, "RGB range");
        }
        for (std::size_t j = 0; j < i; ++j) {
            check(palettes[i].stops != palettes[j].stops, "distinct colours");
        }
    }
    check(qualities[0].samples == 1 && qualities[1].samples == 1 &&
          qualities[2].samples == 2 && qualities[3].samples == 4, "sampling budgets");
    for (int i = 0; i < 4; ++i) {
        check(iterationLimit(i, 3.6) == 256 * (i + 1), "base iterations");
        check(iterationLimit(i, 1.8) == 288 * (i + 1), "one octave of zoom");
    }
    check(iterationLimit(3, 0.00002) == 3259, "deep zoom iterations");
    check(iterationLimit(3, 1e-7) == 4096, "iteration ceiling");
}

void testTour() {
    const auto start = sample(initialElapsed);
    check(initialElapsed == 0 && regionSeconds == 32 && placeCount == 16, "tour duration");
    check(start.region == 0 && start.opacity == 1 && start.span == wideSpan &&
          near(start.real, -0.55) && start.imaginary == 0, "visible whole set at launch");
    check(sample(-1).span == start.span, "negative time clamps to launch");
    check(sample(31.99).opacity == 1 && sample(32).opacity == 0 &&
          near(sample(32.4).opacity, 0.15625) && near(sample(32.8).opacity, 0.5) &&
          sample(33.6).opacity == 1, "smooth dissolve after an automatic change");
    for (int first = 0; first < placeCount; ++first) {
        Settings settings;
        settings.place = first;
        check(adjacent(first, -1) == (first + placeCount - 1) % placeCount &&
              adjacent(first, 1) == (first + 1) % placeCount, "previous and next wrap");
        for (int i = 0; i <= placeCount; ++i) {
            const int index = (first + i) % placeCount;
            const auto& region = regions[index];
            const double time = i * regionSeconds;
            const auto entry = sample(time, settings);
            const auto mid = sample(time + regionSeconds / 2, settings);
            const auto last = sample(time + regionSeconds - 0.001, settings);
            check(entry.region == index && mid.region == index && last.region == index,
                  "tour order from selected place through wraparound");
            check(entry.opacity == (i ? 0.0 : 1.0), "manual selection starts fully visible");
            check(entry.span == region.startSpan && entry.span > mid.span &&
                  mid.span > last.span && last.span >= region.endSpan && region.endSpan > 0,
                  "continuous zoom within place bounds");
            check(near(mid.span / region.startSpan, region.endSpan / mid.span), "exponential zoom");
            check(mid.phase == 0 && mid.opacity == 1, "no automatic palette drift");
            if (index == 0) {
                check(entry.real > mid.real && mid.real > last.real &&
                      std::abs(last.real - region.real) < 0.001, "overview approaches the antenna");
            } else {
                check(mid.real == region.real && mid.imaginary == region.imaginary, "zoom centre");
            }
        }
    }
}

void testPlayback() {
    Settings settings;
    settings.place = placeCount - 1;
    // Both hosts pass speed-adjusted elapsed time. It must be applied exactly once.
    for (double speed : {0.01, 1.0, 2.0}) {
        settings.speed = speed;
        const double duration = 32.0 / speed;
        check(sample((duration - 0.1) * speed, settings).region == settings.place &&
              sample(duration * speed, settings).region == 0, "speed-adjusted place duration");
    }
    settings.speed = 1.0;
    settings.repeat = true;
    settings.cycleColours = true;
    const auto selected = sample(8, settings);
    for (int i = 1; i <= placeCount + 1; ++i) {
        const auto replay = sample(i * regionSeconds + 8, settings);
        check(replay.region == settings.place && replay.span == selected.span,
              "repeat restarts the zoom without advancing");
    }
    check(sample(0, settings).phase == 0 && sample(32, settings).phase == 0.25 &&
          sample(128, settings).phase == 0 && sample(136, settings).phase == selected.phase,
          "palette cycle spans four zooms");
    settings.place = 1;
    check(sample(0, settings).region == 1 && sample(0, settings).opacity == 1,
          "manual selection while repeating");
    settings.repeat = false;
    check(sample(32, settings).region == 2 && sample(32, settings).phase == 0.25,
          "colour cycle continues across automatic changes");
}

void testFraming() {
    const auto view = sample(initialElapsed);
    check(fitView(view, 1920, 1080).span == view.span, "native 16:9 framing");
    check(near(fitView(view, 1440, 1080).span, view.span * 0.75) &&
          near(fitView(view, 3840, 1080).span, view.span * 2), "constant vertical field of view");
    const auto portrait = fitView(view, 1080, 1920);
    check(near(portrait.span, 3.6) && portrait.real == view.real &&
          portrait.imaginary == view.imaginary, "whole set fits in portrait");
}

void checkReference(const View& view) {
    const auto ref = referenceOrbit(view);
    const int landing = regions[view.region].landing;
    const int limit = iterationLimit(0, view.span);
    check(ref.step >= landing && ref.step < limit, "reference leaves iterations for Eco");
    const Complex c(view.real, view.imaginary);
    check(std::abs(ref.fixed * ref.fixed + c - ref.fixed) < 1e-12 &&
          std::abs(2.0 * ref.fixed) > 1, "repelling fixed point");
    // Undo one linear update to verify the handoff occurs at the first safe step.
    check(std::abs(ref.linear) >= 1e-9 &&
          (ref.step == landing || std::abs(ref.linear - view.span) < 1e-9 * std::abs(2.0 * ref.fixed)),
          "reference stops at the first linear displacement of 1e-9");

    // Compare the quadratic shortcut to the full nonlinear perturbation.
    // Adding the offset directly to c would lose it at the deepest places.
    const Complex offset(0.375, -0.125);
    Complex z{}, delta{};
    for (int i = 1; i <= ref.step; ++i) {
        if (i == landing)
            check(std::abs(z + ref.fixed) < 1e-12 && std::abs(z * z + c - ref.fixed) < 1e-12,
                  "critical orbit lands from the negative of the fixed point");
        delta = delta * (2.0 * z + delta) + offset * view.span;
        z = i >= landing ? ref.fixed : z * z + c;
    }
    const auto approximation = offset * (ref.linear + offset * ref.quadratic);
    check(std::abs(approximation - delta) < 1e-12 * std::abs(delta),
          "quadratic approximation preserves the pixel displacement");

    // One pixel from the centre on a 4K display must grow large enough to
    // switch back to ordinary iteration before the shader exhausts its budget.
    const double pixel = 1.0 / 3840;
    delta = pixel * (ref.linear + pixel * ref.quadratic);
    int step = ref.step;
    while (std::norm(delta) < 0.01 && step < limit) {
        delta = delta * (2.0 * ref.fixed + delta) + pixel * view.span;
        ++step;
    }
    check(std::norm(delta) >= 0.01 && step < limit, "4K pixel remains distinguishable on Eco");
}

void testOrbits() {
    bool beyondGoogol = false;
    for (int i = 0; i < placeCount; ++i) {
        Settings settings;
        settings.place = i;
        auto view = sample(0, settings);
        if (!regions[i].landing) {
            check(referenceOrbit(view).step == 0, "ordinary zoom starts from zero");
            check(regions[i].endSpan / 3840 > std::numeric_limits<double>::epsilon(),
                  "ordinary zoom retains pixel separation");
            continue;
        }
        checkReference(view);
        view.span = regions[i].endSpan;
        checkReference(fitView(view, 1080, 1920));
        if (view.span < 1e-100) beyondGoogol = true;
    }
    check(beyondGoogol, "tour reaches a span below 10^-100");
}
} // namespace

int main() {
    testSettings();
    testPresets();
    testTour();
    testPlayback();
    testFraming();
    testOrbits();
    check(!motionDismisses(200, 0, 0.799), "launch grace period");
    check(!motionDismisses(5, 6, 5.0), "pointer jitter");
    check(motionDismisses(-8, 0, 0.8) && motionDismisses(6, 6, 0.9), "pointer movement");
    return EXIT_SUCCESS;
}
