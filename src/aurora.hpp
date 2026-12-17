#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

namespace mb {

// Static artwork for the settings header. A pair of folded light curtains
// fades into the window colour behind the wordmark and the action buttons.
// Render once at twice the usual resolution. No assets or timer required.
struct Aurora {
    static constexpr int width = 1500, height = 164;
    std::vector<std::uint32_t> pixels;

    static double noise(unsigned n) {
        n ^= n >> 16;
        n *= 0x7feb352dU;
        n ^= n >> 15;
        n *= 0x846ca68bU;
        n ^= n >> 16;
        return n / 4294967295.0;
    }

    static double smooth(double x) {
        x = std::clamp(x, 0.0, 1.0);
        return x * x * (3 - 2 * x);
    }

    static double curtain(double d) {
        return std::exp(-std::abs(d) * (d < 0 ? 5 : 19)) + 0.30 * std::exp(-60 * std::abs(d));
    }

    Aurora() : pixels(width * height) {
        for (int i = 0; i < width; ++i) {
            const double x = double(i) / width;
            const double fade = smooth((x - 0.18) * 3.6) * smooth((1 - x) * 5);
            const double ridge = 0.87 + 0.06 * std::sin(36*x) + 0.027 * std::sin(85*x)
                               + 0.011 * std::sin(235*x) + noise(i) * 0.015;
            for (int j = 0; j < height; ++j) {
                const double y = double(j) / height;
                const double t = x + 0.035 * (y - 0.5);
                const double fold = 0.49 + 0.19 * std::sin(16*t + 1.5)
                                  + 0.058 * std::sin(39*t) + 0.021 * std::sin(81*t);
                const double rays = 0.87 + 0.07 * std::sin(521*t) + 0.035 * std::sin(257*t)
                                  + 0.11 * noise(static_cast<unsigned>(1500*(t + 1)));
                const double green = rays * curtain(y - fold) * (0.53 + 0.36 * std::sin(21*t - 2));
                const double violet = rays * curtain(y - 0.42 - 0.23 * std::sin(14*t - 2.2))
                                    * (0.4 + 0.23 * std::sin(38*t));
                const double air = 0.45 + 0.3 * std::cos(8*x + 1.2*y);
                const double sky = fade * smooth((1-y)*4) * (y > ridge ? 0.13 : 1.0);
                const double star = noise(j*width + i + 649);
                const double light = star > 0.9989 ? (star - 0.9989) * 125000 : star * 3;
                auto channel = [sky, light](int base, double colour) {
                    return static_cast<unsigned>(std::min(255., base + sky * (light + colour)));
                };
                pixels[j*width + i] = (channel(13, 9*air + 15*green + 144*violet) << 16) |
                    (channel(15, 15*air + 193*green + 55*violet) << 8) |
                     channel(35, 50*air + 153*green + 220*violet);
            }
        }
    }
};
} // namespace mb
