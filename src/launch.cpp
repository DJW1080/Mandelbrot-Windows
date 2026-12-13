#include "launch.hpp"

#include <limits>

namespace mb {
namespace {
std::wstring_view trim(std::wstring_view text) {
    constexpr auto space = L" \t\r\n";
    const auto start = text.find_first_not_of(space);
    if (start == text.npos) return {};
    return text.substr(start, text.find_last_not_of(space) - start + 1);
}
} // namespace

Launch parseLaunch(std::wstring_view text) {
    text = trim(text);
    if (text.empty()) return {Mode::configure};
    if (text.size() < 2 || (text.front() != L'/' && text.front() != L'-')) return {};

    Mode mode;
    switch (text[1]) {
    case L'S': case L's': return text.size() == 2 ? Launch{Mode::fullscreen} : Launch{};
    case L'C': case L'c': mode = Mode::configure; break;
    case L'P': case L'p': mode = Mode::preview; break;
    default: return {};
    }
    text = trim(text.substr(2));
    if (text.empty()) return mode == Mode::configure ? Launch{mode} : Launch{};
    if (text.front() == L':') text = trim(text.substr(1));
    if (text.size() >= 2 && text.front() == L'"' && text.back() == L'"')
        text = text.substr(1, text.size() - 2);

    // The host normally sends a decimal HWND. Accept explicit hex as well.
    std::uintptr_t base = 10, handle = 0;
    if (text.substr(0, 2) == L"0x" || text.substr(0, 2) == L"0X") {
        base = 16;
        text.remove_prefix(2);
    }
    if (text.empty()) return {};
    for (const wchar_t c : text) {
        std::uintptr_t digit;
        if (c >= L'0' && c <= L'9') digit = c - L'0';
        else if (c >= L'a' && c <= L'f') digit = c - L'a' + 10;
        else if (c >= L'A' && c <= L'F') digit = c - L'A' + 10;
        else return {};
        if (digit >= base || handle > (std::numeric_limits<std::uintptr_t>::max() - digit) / base)
            return {};
        handle = handle * base + digit;
    }
    if (!handle && mode == Mode::preview) return {};
    return {mode, handle};
}
} // namespace mb
