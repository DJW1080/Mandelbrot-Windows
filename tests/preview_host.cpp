#include <windows.h>

#include <cstdint>
#include <iostream>
#include <string>

namespace {
// The saver can send messages to its parent while creating or destroying its
// child. Keep the host responsive during every wait, including process exit.
template<class Predicate>
bool waitUntil(DWORD timeout, Predicate done) {
    const ULONGLONG deadline = GetTickCount64() + timeout;
    do {
        MSG msg;
        while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
        if (done()) return true;
        MsgWaitForMultipleObjects(0, nullptr, FALSE, 20, QS_ALLINPUT);
    } while (GetTickCount64() < deadline);
    return false;
}

bool fillsHost(HWND host, HWND child, DWORD processId) {
    DWORD owner = 0;
    GetWindowThreadProcessId(child, &owner);
    if (owner != processId || GetParent(child) != host || !IsWindowVisible(child)) return false;
    RECT expected{}, actual{};
    if (!GetClientRect(host, &expected) || !GetWindowRect(child, &actual)) return false;
    MapWindowPoints(host, nullptr, reinterpret_cast<POINT*>(&expected), 2);
    return EqualRect(&expected, &actual);
}

bool checkPreview(HWND host, const PROCESS_INFORMATION& saver) {
    HWND child = nullptr;
    if (!waitUntil(10000, [&] {
            child = GetWindow(host, GW_CHILD);
            return child && fillsHost(host, child, saver.dwProcessId);
        })) {
        std::cerr << "Preview did not appear inside the host.\n";
        return false;
    }
    if (!SetWindowPos(host, nullptr, 0, 0, 420, 260, SWP_NOMOVE | SWP_NOZORDER) ||
        !waitUntil(5000, [&] { return fillsHost(host, child, saver.dwProcessId); })) {
        std::cerr << "Preview did not follow the host resize.\n";
        return false;
    }
    if (!PostMessageW(child, WM_KEYDOWN, VK_ESCAPE, 1) ||
        !PostMessageW(child, WM_KEYUP, VK_ESCAPE, 0xc0000001) ||
        waitUntil(800, [&] {
            return WaitForSingleObject(saver.hProcess, 0) != WAIT_TIMEOUT ||
                   !fillsHost(host, child, saver.dwProcessId);
        })) {
        std::cerr << "Preview failed to stay open after Escape.\n";
        return false;
    }
    return true;
}
} // namespace

int wmain(int argc, wchar_t** argv) {
    if (argc != 2) {
        std::cerr << "Usage: preview_host.exe <absolute path to saver.scr>\n";
        return 2;
    }
    SetProcessDPIAware();
    HWND host = CreateWindowExW(0, L"STATIC", L"Preview host",
        WS_POPUP | WS_VISIBLE | WS_CLIPCHILDREN, 40, 40, 320, 200,
        nullptr, nullptr, GetModuleHandleW(nullptr), nullptr);
    if (!host) {
        std::cerr << "Host creation failed with error " << GetLastError() << '\n';
        return 1;
    }
    std::wstring command = L"\"" + std::wstring(argv[1]) + L"\" /p " +
                           std::to_wstring(reinterpret_cast<std::uintptr_t>(host));
    STARTUPINFOW startup{};
    startup.cb = sizeof(startup);
    PROCESS_INFORMATION saver{};
    if (!CreateProcessW(argv[1], command.data(), nullptr, nullptr, FALSE, 0, nullptr, nullptr,
                        &startup, &saver)) {
        std::cerr << "Saver launch failed with error " << GetLastError() << '\n';
        DestroyWindow(host);
        return 1;
    }
    CloseHandle(saver.hThread);
    bool passed = checkPreview(host, saver);
    DestroyWindow(host);
    if (!waitUntil(5000, [&] { return WaitForSingleObject(saver.hProcess, 0) == WAIT_OBJECT_0; })) {
        std::cerr << "Preview process stayed alive after its host was destroyed.\n";
        TerminateProcess(saver.hProcess, 1);
        WaitForSingleObject(saver.hProcess, 2000);
        passed = false;
    }
    DWORD status = 0;
    if (!GetExitCodeProcess(saver.hProcess, &status) || status != 0) {
        std::cerr << "Preview process failed with status " << status << '\n';
        passed = false;
    }
    CloseHandle(saver.hProcess);
    if (passed) std::cout << "Preview host test passed.\n";
    return passed ? 0 : 1;
}
