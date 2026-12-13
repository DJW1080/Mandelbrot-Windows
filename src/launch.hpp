#pragma once

#include <cstdint>
#include <string_view>

namespace mb {

enum class Mode { invalid, configure, fullscreen, preview };
struct Launch {
    Mode mode = Mode::invalid;
    std::uintptr_t parent = 0;
};

Launch parseLaunch(std::wstring_view arguments);

} // namespace mb
