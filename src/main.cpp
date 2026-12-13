#include "launch.hpp"
#include "saver.hpp"

#include <commctrl.h>
#include <cmath>
#include <exception>

namespace mb {
namespace {
constexpr wchar_t registryKey[] = L"Software\\Mandelbrot Screen Saver";
constexpr wchar_t valueName[] = L"Preferences";
constexpr DWORD version = 1;

// One value keeps all three controls consistent between /c, /p and /s.
struct Preferences {
    DWORD format, palette, quality, speedMillionths;
};

bool loadSettings(Settings& settings) {
    Preferences data{};
    DWORD size = sizeof data;
    const auto result = RegGetValueW(HKEY_CURRENT_USER, registryKey, valueName,
                                     RRF_RT_REG_BINARY, nullptr, &data, &size);
    if (result == ERROR_FILE_NOT_FOUND || result == ERROR_PATH_NOT_FOUND) return true;
    if (result != ERROR_SUCCESS || size != sizeof data || data.format != version) return false;
    Settings candidate{static_cast<int>(data.palette), static_cast<int>(data.quality),
                       data.speedMillionths / 1e6};
    if (!valid(candidate)) return false;
    settings = candidate;
    return true;
}
} // namespace

LSTATUS saveSettings(const Settings& settings) {
    if (!valid(settings)) return ERROR_INVALID_DATA;
    const Preferences data{version, static_cast<DWORD>(settings.palette),
                           static_cast<DWORD>(settings.quality),
                           static_cast<DWORD>(std::lround(settings.speed * 1e6))};
    return RegSetKeyValueW(HKEY_CURRENT_USER, registryKey, valueName, REG_BINARY, &data, sizeof data);
}
} // namespace mb

int WINAPI wWinMain(HINSTANCE, HINSTANCE, LPWSTR arguments, int) {
    using namespace mb;
    const auto launch = parseLaunch(arguments);
    if (launch.mode == Mode::invalid) return 2;
    auto parent = reinterpret_cast<HWND>(launch.parent);
    if (parent && !IsWindow(parent)) {
        if (launch.mode == Mode::preview) return 2;
        parent = nullptr;
    }
    Settings settings;
    const bool unreadable = !loadSettings(settings);
    if (!Canvas::registerClass()) return 1;

    try {
        if (launch.mode == Mode::configure) {
            INITCOMMONCONTROLSEX controls{sizeof controls, ICC_BAR_CLASSES | ICC_STANDARD_CLASSES};
            InitCommonControlsEx(&controls);
            return configure(parent, settings, unreadable);
        }
        runSaver(parent, settings);
        return 0;
    } catch (const std::exception& error) {
        // Never leave an unattended error dialog on the screen saver desktop.
        OutputDebugStringA(error.what());
        if (launch.mode == Mode::configure)
            MessageBoxA(parent, error.what(), "Mandelbrot Screen Saver", MB_ICONERROR);
        return 1;
    }
}
