#pragma once

#include "model.hpp"

#include <cmath>
#include <cstdint>

namespace mb {

// One REG_BINARY value keeps all choices consistent between /c, /p and /s.
// Version 1 ended at speedMillionths and always animated the colours.
struct Preferences {
    std::uint32_t format, palette, quality, speedMillionths, place, repeat, cycleColours;
};

inline bool decode(const Preferences& data, std::size_t size, Settings& settings) {
    const bool legacy = data.format == 1 && size == 16;
    if (legacy) {
        if (data.palette >= gardenPalette) return false;
    } else if (data.format != 2 || size != sizeof data || data.repeat > 1 || data.cycleColours > 1) {
        return false;
    }
    const Settings candidate{static_cast<int>(data.palette), static_cast<int>(data.quality),
                             data.speedMillionths / 1e6, legacy ? 0 : static_cast<int>(data.place),
                             !legacy && data.repeat != 0, legacy || data.cycleColours != 0};
    if (!valid(candidate)) return false;
    settings = candidate;
    return true;
}

inline Preferences encode(const Settings& settings) {
    return {2, static_cast<std::uint32_t>(settings.palette), static_cast<std::uint32_t>(settings.quality),
            static_cast<std::uint32_t>(std::lround(settings.speed * 1e6)),
            static_cast<std::uint32_t>(settings.place), settings.repeat, settings.cycleColours};
}

} // namespace mb
