#include "preferences.hpp"

#include <iostream>

namespace {
bool test() {
    using namespace mb;
    Settings s{};
    const Preferences old{1, 9, 2, 500000, 0, 0, 0};
    if (!decode(old, 16, s) || s.palette != 9 || s.quality != 2 || s.speed != 0.5 ||
        !s.cycleColours || s.repeat || s.place != 0) return false;
    if (decode(old, sizeof old, s) || decode({1, 12, 0, 10000, 0, 0, 0}, 16, s)) return false;
    const Settings custom{gardenPalette, 1, 0.012345, 3, true, false};
    auto data = encode(custom);
    if (!decode(data, sizeof data, s) || s.palette != custom.palette || s.quality != custom.quality ||
        s.speed != custom.speed || s.place != custom.place || !s.repeat || s.cycleColours) return false;
    if (decode(data, 16, s)) return false;
    data.repeat = 2;
    if (decode(data, sizeof data, s)) return false;
    data.repeat = 0;
    data.place = static_cast<std::uint32_t>(regions.size());
    return !decode(data, sizeof data, s) && s.repeat && s.place == custom.place;
}
} // namespace

int main() {
    if (test()) return 0;
    std::cerr << "Preferences failed to migrate, round trip or reject invalid input.\n";
    return 1;
}
