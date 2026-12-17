#include "model.hpp"

#include <algorithm>
#include <cmath>

namespace mb {
namespace {
constexpr double fadeSeconds = 1.6;
constexpr double paletteSeconds = 128.0;
constexpr double referenceSpan = 3.6;
constexpr double maxIterations = 4096.0;
} // namespace

bool valid(const Settings& settings) {
    return settings.palette >= 0 && settings.palette < static_cast<int>(palettes.size())
        && settings.quality >= 0 && settings.quality < static_cast<int>(qualities.size())
        && settings.place >= 0 && settings.place < static_cast<int>(regions.size())
        && settings.speed >= minSpeed && settings.speed <= maxSpeed;
}

double speedToPosition(double speed) {
    return std::log(speed / minSpeed) / std::log(maxSpeed / minSpeed);
}

double positionToSpeed(double position) {
    return std::clamp(minSpeed * std::pow(maxSpeed / minSpeed, position), minSpeed, maxSpeed);
}

int iterationLimit(int quality, double span) {
    const auto& preset = qualities[quality];
    const double octaves = std::max(0.0, std::log2(referenceSpan / span));
    const double limit = preset.baseIterations + std::ceil(octaves * preset.iterationsPerOctave);
    return static_cast<int>(std::min(maxIterations, limit));
}

int adjacent(int place, int direction) {
    const int count = static_cast<int>(regions.size());
    return (place + direction + count) % count;
}

View sample(double elapsed, const Settings& settings) {
    elapsed = std::max(0.0, elapsed);
    const double cycle = std::fmod(elapsed, regionSeconds * regions.size());
    const int index = adjacent(settings.place, settings.repeat ? 0 : static_cast<int>(cycle / regionSeconds));
    const auto& region = regions[index];
    const double local = std::fmod(cycle, regionSeconds);
    const double span = region.startSpan * std::pow(region.endSpan / region.startSpan,
                                                   local / regionSeconds);
    // At a constant fraction of the shrinking frame, the antenna island
    // stays in view all the way from the overview to the first close-up.
    double real = region.real;
    if (index == 0)
        real += (-0.55 - real) * (span - region.endSpan) / (region.startSpan - region.endSpan);

    // A new selection starts fully visible. Automatic changes dissolve from
    // the previous frame without leaving a blank screen between places.
    const double fade = elapsed < regionSeconds ? 1.0 : std::min(1.0, local / fadeSeconds);
    const double phase = settings.cycleColours ? std::fmod(elapsed, paletteSeconds) / paletteSeconds : 0.0;
    return {index, real, region.imaginary, span, fade * fade * (3 - 2 * fade), phase};
}

View fitView(View view, int width, int height) {
    // Preserve the 16:9 vertical framing on wide monitors and leave room
    // for the full width of the set on portrait monitors.
    view.span *= std::max(0.6, 9.0 * width / (16.0 * height));
    return view;
}

bool motionDismisses(int dx, int dy, double elapsed) {
    return elapsed >= motionGraceSeconds && std::hypot(dx, dy) >= 8.0;
}

} // namespace mb
