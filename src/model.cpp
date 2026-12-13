#include "model.hpp"

#include <algorithm>
#include <cmath>

namespace mb {
namespace {
constexpr double regionSeconds = 40.0;
constexpr double fadeSeconds = 1.6;
constexpr double paletteSeconds = 160.0;
constexpr double referenceSpan = 3.6;
constexpr double maxIterations = 4096.0;
} // namespace

bool valid(const Settings& settings) {
    return settings.palette >= 0 && settings.palette < static_cast<int>(palettes.size())
        && settings.quality >= 0 && settings.quality < static_cast<int>(qualities.size())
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

View sample(double elapsed) {
    elapsed = std::max(0.0, elapsed);
    const double cycle = std::fmod(elapsed, regionSeconds * regions.size());
    const int index = static_cast<int>(cycle / regionSeconds);
    const auto& region = regions[index];
    const double local = cycle - index * regionSeconds;
    const double span = region.startSpan * std::pow(region.endSpan / region.startSpan,
                                                   local / regionSeconds);
    // Jump to the next centre only at black. Colour phase continues across fades.
    const double opacity = std::min({1.0, local / fadeSeconds, (regionSeconds - local) / fadeSeconds});
    return {index, region.real, region.imaginary, span, opacity,
            std::fmod(elapsed, paletteSeconds) / paletteSeconds};
}

double nextRegion(double elapsed) {
    return (std::floor(elapsed / regionSeconds) + 1.0) * regionSeconds + initialElapsed;
}

bool motionDismisses(int dx, int dy, double elapsed) {
    return elapsed >= motionGraceSeconds && std::hypot(dx, dy) >= 8.0;
}

} // namespace mb
