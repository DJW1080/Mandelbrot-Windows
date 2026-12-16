#include <windows.h>

#include "../src/resource.h"

#include <cwchar>
#include <iostream>
#include <string>

namespace {
HWND foregroundCanvas(DWORD processId) {
    const HWND window = GetForegroundWindow();
    DWORD owner = 0;
    wchar_t name[64]{};
    if (!window || !GetWindowThreadProcessId(window, &owner) || owner != processId ||
        !IsWindowVisible(window) || !GetClassNameW(window, name, 64) ||
        std::wcscmp(name, TEXT(CANVAS_CLASS)) != 0) return nullptr;
    return window;
}

bool checkFullscreen(const PROCESS_INFORMATION& saver) {
    HWND window = nullptr;
    const auto deadline = GetTickCount64() + 10000;
    while (GetTickCount64() < deadline && WaitForSingleObject(saver.hProcess, 20) == WAIT_TIMEOUT) {
        window = foregroundCanvas(saver.dwProcessId);
        if (window) break;
    }
    if (!window) {
        std::cerr << "Full-screen saver did not reach the foreground.\n";
        return false;
    }

    // Deliver notifications directly to the test process. The foreground
    // window, actual monitor configuration and user input remain unchanged.
    auto survives = [&](UINT message, WPARAM wp, LPARAM lp) {
        DWORD_PTR result = 0;
        return foregroundCanvas(saver.dwProcessId) == window &&
               SendMessageTimeoutW(window, message, wp, lp, SMTO_ABORTIFHUNG | SMTO_BLOCK,
                                   4000, &result) &&
               WaitForSingleObject(saver.hProcess, 1000) == WAIT_TIMEOUT &&
               foregroundCanvas(saver.dwProcessId) == window;
    };
    if (!survives(WM_ACTIVATEAPP, FALSE, GetCurrentThreadId())) {
        std::cerr << "Saver did not survive a stale deactivation notification.\n";
        return false;
    }
    DEVMODEW mode{};
    mode.dmSize = sizeof mode;
    if (!EnumDisplaySettingsW(nullptr, ENUM_CURRENT_SETTINGS, &mode) ||
        !survives(WM_DISPLAYCHANGE, mode.dmBitsPerPel, MAKELPARAM(mode.dmPelsWidth, mode.dmPelsHeight))) {
        std::cerr << "Saver did not survive an unchanged display notification.\n";
        return false;
    }
    if (!PostMessageW(window, WM_KEYDOWN, VK_ESCAPE, 1) ||
        WaitForSingleObject(saver.hProcess, 5000) != WAIT_OBJECT_0) {
        std::cerr << "Saver did not exit on Escape.\n";
        return false;
    }
    return true;
}
} // namespace

int wmain(int argc, wchar_t** argv) {
    if (argc != 2) {
        std::cerr << "Usage: fullscreen_host.exe <absolute path to saver.scr>\n";
        return 2;
    }
    std::wstring command = L"\"" + std::wstring(argv[1]) + L"\" /s";
    STARTUPINFOW startup{};
    startup.cb = sizeof startup;
    PROCESS_INFORMATION saver{};
    if (!CreateProcessW(argv[1], command.data(), nullptr, nullptr, FALSE, 0, nullptr, nullptr,
                        &startup, &saver)) {
        std::cerr << "Saver launch failed with error " << GetLastError() << '\n';
        return 1;
    }
    AllowSetForegroundWindow(saver.dwProcessId);
    CloseHandle(saver.hThread);
    const bool passed = checkFullscreen(saver);
    if (!passed && WaitForSingleObject(saver.hProcess, 0) == WAIT_TIMEOUT) {
        TerminateProcess(saver.hProcess, 1);
        WaitForSingleObject(saver.hProcess, 2000);
    }
    DWORD status = 0;
    const bool exitedCleanly = GetExitCodeProcess(saver.hProcess, &status) && status == 0;
    CloseHandle(saver.hProcess);
    if (!passed || !exitedCleanly) {
        std::cerr << "Full-screen saver exit status " << status << '\n';
        return 1;
    }
    std::cout << "Full-screen host test passed.\n";
    return 0;
}
