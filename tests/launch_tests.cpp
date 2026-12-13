#include "launch.hpp"

#include <cstdlib>
#include <iostream>

namespace {
using mb::Mode;

void check(const wchar_t* args, Mode mode, std::uintptr_t handle = 0) {
    const auto actual = mb::parseLaunch(args);
    if (actual.mode != mode || actual.parent != handle) {
        std::wcerr << L"Unexpected launch mode or handle for " << args << L'\n';
        std::exit(EXIT_FAILURE);
    }
}
} // namespace

int main() {
    check(L"", Mode::configure);
    check(L"/c", Mode::configure);
    check(L"/C:42", Mode::configure, 42);
    check(L"-c 0", Mode::configure);
    check(L" /s ", Mode::fullscreen);
    check(L"-S", Mode::fullscreen);
    check(L"/p 00123", Mode::preview, 123);
    check(L"/P:0xFA", Mode::preview, 250);
    check(L"/p \"42\"", Mode::preview, 42);
    if (sizeof(std::uintptr_t) == 8)
        check(L"/p 8589934593", Mode::preview, static_cast<std::uintptr_t>(8589934593ULL));
    for (auto bad : {L"/p", L"/p:0", L"/p:-1", L"/c:123abc", L"/p 1 2", L"/s 1",
                     L"/p 18446744073709551616", L"/p 0x", L"foo", L"/a", L"/"}) {
        check(bad, Mode::invalid);
    }
}
