#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace mb {

struct Extent {
    int width, height;
};

// A completed image is already one refinement period old and must last for
// another. Plan for at most 30% enlargement over those two periods.
inline int refinementFrames(double previousSpan, double span) {
    if (previousSpan <= span) return 8; // Conservative first image after a jump.
    const double frames = std::log(1.30) / (2 * std::log(previousSpan / span));
    return static_cast<int>(std::clamp(frames, 1.0, 30.0));
}

inline Extent fitImage(int width, int height, int pixels) {
    if (double(width) * height <= pixels) return {width, height};
    const double scale = std::sqrt(pixels / (double(width) * height));
    // Round height up so the sampled image always covers the destination.
    const int w = std::max(1, static_cast<int>(width * scale));
    return {w, std::max(1, static_cast<int>(std::ceil(double(w) * height / width)))};
}

struct DetailBudget {
    static constexpr int initialPixels = 130000;
    int pixels = initialPixels;

    // Target 12 ms of orbit work per presentation. Leave room for compositing,
    // the window system and input. Limit growth as orbit cost varies by row.
    void observe(int rendered, std::uint64_t nanoseconds) {
        if (!nanoseconds || rendered <= 0) return;
        const double target = 12e6 * rendered / static_cast<double>(nanoseconds);
        pixels = static_cast<int>(std::clamp(target, 32768.0, std::min(4194304.0, 2.0 * pixels)));
    }

    int rows(int width) const { return std::max(1, pixels / width); }
};

} // namespace mb
