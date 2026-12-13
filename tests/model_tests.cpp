#include "model.hpp"

#include <cmath>
#include <cstdlib>
#include <iostream>
#include <limits>
#include <string_view>

namespace {
using namespace mb;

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
    check(std::wstring_view(palettes[defaults.palette].name) == L"Aurora", "default theme");
    check(std::wstring_view(qualities[defaults.quality].name) == L"Ultra", "default quality");
    check(valid({11, 0, 0.01}) && valid({0, 3, 2.0}), "inclusive limits");
    check(!valid({-1, 0}) && !valid({12, 0}) && !valid({0, -1}) && !valid({0, 4}),
          "invalid preset indices");
    for (double speed : {0.0, 0.0099, 2.001, std::numeric_limits<double>::infinity(),
                         std::numeric_limits<double>::quiet_NaN()}) {
        check(!valid({0, 0, speed}), "invalid speed");
    }
    check(positionToSpeed(0) == 0.01 && positionToSpeed(1) == 2.0, "speed endpoints");
    check(near(positionToSpeed(0.5), std::sqrt(0.02)), "logarithmic midpoint");
    for (double speed : {0.01, 0.025, 0.1, 0.5, 1.0, 1.3, 2.0}) {
        check(near(positionToSpeed(speedToPosition(speed)), speed), "speed round trip");
    }
}

void testPresets() {
    check(palettes.size() == 12, "theme count");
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
    check(start.region == 0 && start.opacity == 1 && near(start.span, 0.059099238331808406),
          "visible opening view");
    check(near(sample(0.8).opacity, 0.5) && near(sample(39.2).opacity, 0.5), "fade symmetry");
    check(sample(40).opacity == 0 && sample(40).region == 1, "transition through black");
    check(near(sample(60).span, 2.4) && near(sample(60).phase, 0.375), "exponential zoom and phase");
    check(nextRegion(39.9) == 42 && nextRegion(40) == 82, "next region starts after fade");
    check(sample(nextRegion(123)).region == 0, "next region wraps");
    for (int i = 0; i < 4800; ++i) {
        const auto view = sample(i * 0.1);
        check(view.region == (i / 400) % 4, "region order");
        const auto& region = regions[view.region];
        check(view.real == region.real && view.imaginary == region.imaginary, "zoom centre");
        check(view.span >= region.endSpan && view.span <= region.startSpan, "zoom bounds");
        check(view.opacity >= 0 && view.opacity <= 1 && view.phase >= 0 && view.phase < 1,
              "opacity and phase bounds");
    }
}
} // namespace

int main() {
    testSettings();
    testPresets();
    testTour();
    check(!motionDismisses(200, 0, 0.799), "launch grace period");
    check(!motionDismisses(5, 6, 5.0), "pointer jitter");
    check(motionDismisses(-8, 0, 0.8) && motionDismisses(6, 6, 0.9), "pointer movement");
    return EXIT_SUCCESS;
}
