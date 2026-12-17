#include <windows.h>
#include <commctrl.h>

#include "../src/model.hpp"
#include "../src/resource.h"

#include <iostream>
#include <stdexcept>
#include <string>

namespace {
void check(bool condition, const char* message) {
    if (!condition) throw std::runtime_error(message);
}

struct Dialog {
    DWORD process;
    HWND window = nullptr;

    bool owns(HWND target) const {
        DWORD owner = 0;
        return target && GetWindowThreadProcessId(target, &owner) && owner == process;
    }

    static BOOL CALLBACK find(HWND candidate, LPARAM data) {
        auto& dialog = *reinterpret_cast<Dialog*>(data);
        if (!dialog.owns(candidate) || !IsWindowVisible(candidate) ||
            !GetDlgItem(candidate, ID_LIST) || !GetDlgItem(candidate, ID_STUDIO)) return TRUE;
        dialog.window = candidate;
        return FALSE;
    }

    HWND control(int id) const {
        HWND child = GetDlgItem(window, id);
        if (!owns(child) || !IsWindowVisible(child) || !IsWindowEnabled(child))
            throw std::runtime_error("Unavailable control " + std::to_string(id));
        return child;
    }

    DWORD_PTR send(HWND target, UINT message, WPARAM wp = 0, LPARAM lp = 0) const {
        DWORD_PTR result = 0;
        check(owns(target) && SendMessageTimeoutW(target, message, wp, lp,
              SMTO_ABORTIFHUNG | SMTO_BLOCK, 4000, &result), "Dialog did not respond");
        return result;
    }

    std::wstring text(int id) const {
        wchar_t value[128]{};
        send(GetDlgItem(window, id), WM_GETTEXT, 128, reinterpret_cast<LPARAM>(value));
        return value;
    }

    // Deliver notifications only to this dialog, without activating it or injecting input.
    void command(int id, int event = BN_CLICKED) const {
        send(window, WM_COMMAND, MAKEWPARAM(id, event), reinterpret_cast<LPARAM>(control(id)));
    }

    void slide(int id, int position) const {
        const auto slider = control(id);
        send(slider, TBM_SETPOS, TRUE, position);
        send(window, WM_HSCROLL, MAKEWPARAM(TB_THUMBPOSITION, position),
             reinterpret_cast<LPARAM>(slider));
        check(send(slider, TBM_GETPOS) == static_cast<DWORD_PTR>(position), "Slider did not move");
    }
};

void checkSettings(const PROCESS_INFORMATION& saver) {
    Dialog dialog{saver.dwProcessId};
    const auto deadline = GetTickCount64() + 10000;
    while (GetTickCount64() < deadline && WaitForSingleObject(saver.hProcess, 20) == WAIT_TIMEOUT) {
        if (!dialog.window)
            EnumThreadWindows(saver.dwThreadId, Dialog::find, reinterpret_cast<LPARAM>(&dialog));
        if (dialog.window && (!dialog.text(ID_DEVICE).empty() ||
                              IsWindowVisible(GetDlgItem(dialog.window, ID_FAILURE)))) break;
    }
    check(dialog.window && !dialog.text(ID_DEVICE).empty(), "Settings preview did not start");
    for (int id : {ID_CANVAS, ID_IMAGE, ID_FULL, IDOK, IDCANCEL}) dialog.control(id);

    const auto list = dialog.control(ID_LIST);
    constexpr auto count = mb::regions.size();
    check(dialog.send(list, LB_GETCOUNT) == count, "Wrong number of places");
    const auto scroll = dialog.control(ID_LIST_SCROLL);
    const auto last = dialog.send(scroll, TBM_GETRANGEMAX);
    check(last > 0 && last < count, "Invalid place scroll range");
    const auto playing = dialog.text(ID_PAUSE);
    dialog.command(ID_PAUSE);
    check(dialog.text(ID_PAUSE) != playing, "Pause did not change playback state");

    const auto before = dialog.send(list, LB_GETCURSEL);
    for (const auto top : {last, DWORD_PTR{0}}) {
        dialog.send(scroll, TBM_SETPOS, TRUE, top);
        dialog.send(dialog.window, WM_VSCROLL, MAKEWPARAM(TB_THUMBPOSITION, top),
                    reinterpret_cast<LPARAM>(scroll));
        check(dialog.send(list, LB_GETTOPINDEX) == top && dialog.send(list, LB_GETCURSEL) == before,
              "Scrolling should move the list without changing the preview");
    }
    const auto place = before == 0 ? count - 1 : 0;
    auto selected = [&](size_t index) {
        return dialog.send(list, LB_GETCURSEL) == index &&
               dialog.text(ID_REGION) == mb::regions[index].name;
    };
    dialog.send(list, LB_SETCURSEL, place);
    dialog.command(ID_LIST, LBN_SELCHANGE);
    check(selected(place), "List selection did not jump to the place");
    dialog.command(ID_NEXT);
    check(selected((place + 1) % count), "Next did not advance the place");
    dialog.command(ID_PREVIOUS);
    check(selected(place), "Previous did not restore the place");
    const auto progress = dialog.text(ID_REGION_NUMBER);
    dialog.slide(ID_TIMELINE, 500);
    check(dialog.text(ID_REGION_NUMBER) != progress, "Seeking did not change zoom");

    dialog.command(ID_STUDIO);
    check(!IsWindowVisible(list) && !IsWindowVisible(scroll) && dialog.text(ID_START).find(mb::regions[place].name) !=
          std::wstring::npos, "Studio did not show the selected place");
    for (int id : {ID_REPEAT, ID_CYCLE, ID_COPY}) dialog.control(id);
    check(dialog.send(dialog.control(ID_PALETTE), CB_GETCOUNT) == mb::palettes.size(),
          "Wrong number of palettes");
    const auto quality = dialog.control(ID_QUALITY);
    check(dialog.send(quality, CB_GETCOUNT) == mb::qualities.size(), "Wrong number of qualities");
    const auto note = dialog.text(ID_QUALITY_INFO);
    dialog.send(quality, CB_SETCURSEL, dialog.send(quality, CB_GETCURSEL) == 0 ? 1 : 0);
    dialog.command(ID_QUALITY, CBN_SELCHANGE);
    check(dialog.text(ID_QUALITY_INFO) != note, "Quality description did not update");
    dialog.slide(ID_SPEED, 0);
    const auto slow = dialog.text(ID_RATE);
    dialog.slide(ID_SPEED, 1000);
    check(dialog.text(ID_RATE) != slow, "Speed label did not update");
    dialog.command(ID_PLACES);
    check(IsWindowVisible(list) && IsWindowVisible(scroll) && !IsWindowVisible(quality) && selected(place),
          "Returning to Places lost the selection");
    dialog.command(ID_PAUSE);
    check(dialog.text(ID_PAUSE) == playing, "Resume did not restore playback");
    dialog.command(IDCANCEL);
    check(WaitForSingleObject(saver.hProcess, 5000) == WAIT_OBJECT_0, "Cancel did not exit");
}
} // namespace

int wmain(int argc, wchar_t** argv) {
    if (argc != 2) {
        std::cerr << "Usage: settings_host.exe <absolute path to saver.scr>\n";
        return 2;
    }
    std::wstring command = L"\"" + std::wstring(argv[1]) + L"\" /c";
    STARTUPINFOW startup{};
    startup.cb = sizeof startup;
    startup.dwFlags = STARTF_USESHOWWINDOW;
    startup.wShowWindow = SW_SHOWNOACTIVATE;
    PROCESS_INFORMATION saver{};
    if (!CreateProcessW(argv[1], command.data(), nullptr, nullptr, FALSE, 0, nullptr, nullptr,
                        &startup, &saver)) {
        std::cerr << "Settings launch failed with error " << GetLastError() << '\n';
        return 1;
    }
    CloseHandle(saver.hThread);
    try {
        checkSettings(saver);
        DWORD status = 0;
        check(GetExitCodeProcess(saver.hProcess, &status) && status == 0, "Settings exited with error");
    } catch (const std::exception& error) {
        std::cerr << "Settings host test failed: " << error.what() << '\n';
        if (WaitForSingleObject(saver.hProcess, 0) == WAIT_TIMEOUT) {
            TerminateProcess(saver.hProcess, 1);
            WaitForSingleObject(saver.hProcess, 2000);
        }
        CloseHandle(saver.hProcess);
        return 1;
    }
    CloseHandle(saver.hProcess);
    std::cout << "Settings host test passed.\n";
    return 0;
}
