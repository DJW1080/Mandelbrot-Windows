#include "saver.hpp"
#include "layout.hpp"

#include <commctrl.h>
#include <algorithm>
#include <cmath>
#include <cwchar>
#include <stdexcept>
#include <vector>

namespace mb {
namespace {
constexpr int sliderSteps = 1000;
constexpr UINT_PTR renderTimer = 1;
constexpr UINT refreshFonts = WM_APP + 1;

struct Layout {
    struct Item { int id; RECT units; };
    std::vector<Item> items;
    DialogLayout geometry{DIALOG_WIDTH, DIALOG_HEIGHT};

    void place(HWND window) const {
        const int x = GetScrollPos(window, SB_HORZ);
        const int y = GetScrollPos(window, SB_VERT);
        for (const auto& item : items) {
            const auto child = GetDlgItem(window, item.id);
            if (!child) continue; // A failed preview destroys its canvas.
            RECT r = geometry.place(item.id, item.units);
            MapDialogRect(window, &r);
            OffsetRect(&r, -x, -y);
            UINT flags = SWP_NOZORDER | SWP_NOACTIVATE | SWP_NOCOPYBITS;
            if (item.id == ID_PALETTE || item.id == ID_QUALITY) flags |= SWP_NOSIZE;
            SetWindowPos(child, nullptr, r.left, r.top, r.right - r.left, r.bottom - r.top, flags);
        }
        // Previously clipped areas can contain pixels from the OpenGL canvas.
        RedrawWindow(window, nullptr, nullptr, RDW_INVALIDATE | RDW_ERASE | RDW_ALLCHILDREN);
    }

    void scroll(HWND window, int bar, int action, int wheel = 0) const {
        SCROLLINFO info{};
        info.cbSize = sizeof info;
        info.fMask = SIF_ALL;
        if (!GetScrollInfo(window, bar, &info)) return;
        const int page = static_cast<int>(info.nPage);
        const int line = std::max(1, page / 10);
        switch (action) {
        case SB_LINEUP: info.nPos -= line; break;
        case SB_LINEDOWN: info.nPos += line; break;
        case SB_PAGEUP: info.nPos -= page; break;
        case SB_PAGEDOWN: info.nPos += page; break;
        case SB_TOP: info.nPos = info.nMin; break;
        case SB_BOTTOM: info.nPos = info.nMax; break;
        case SB_THUMBPOSITION: case SB_THUMBTRACK: info.nPos = info.nTrackPos; break;
        default:
            if (!wheel) return;
            info.nPos -= MulDiv(wheel, line, WHEEL_DELTA);
        }
        info.fMask = SIF_POS;
        SetScrollInfo(window, bar, &info, TRUE);
        place(window);
    }

    // Keep keyboard navigation usable on screens smaller than the compact layout.
    static LRESULT CALLBACK focus(HWND child, UINT msg, WPARAM wp, LPARAM lp,
                                  UINT_PTR, DWORD_PTR data) {
        if (msg == WM_SETFOCUS) {
            const HWND window = GetParent(child);
            RECT r{}, client{};
            GetWindowRect(child, &r);
            MapWindowPoints(nullptr, window, reinterpret_cast<POINT*>(&r), 2);
            GetClientRect(window, &client);
            InflateRect(&r, 8, 8);
            const int x = r.left < 0 ? r.left : std::max(0L, r.right - client.right);
            const int y = r.top < 0 ? r.top : std::max(0L, r.bottom - client.bottom);
            if (x || y) {
                SetScrollPos(window, SB_HORZ, GetScrollPos(window, SB_HORZ) + x, TRUE);
                SetScrollPos(window, SB_VERT, GetScrollPos(window, SB_VERT) + y, TRUE);
                reinterpret_cast<Layout*>(data)->place(window);
            }
        }
        return DefSubclassProc(child, msg, wp, lp);
    }

    static void setRange(HWND window, int bar, int extent) {
        RECT client{};
        GetClientRect(window, &client);
        const auto page = static_cast<UINT>(bar == SB_HORZ ? client.right : client.bottom);
        SCROLLINFO info{sizeof info, SIF_RANGE | SIF_PAGE | SIF_POS, 0, extent - 1, page, 0, 0};
        SetScrollInfo(window, bar, &info, TRUE);
    }

    void fit(HWND window) {
        RECT outer{}, client{}, normal{0, 0, DIALOG_WIDTH, DIALOG_HEIGHT};
        ShowScrollBar(window, SB_BOTH, FALSE);
        GetWindowRect(window, &outer);
        GetClientRect(window, &client);
        MapDialogRect(window, &normal);
        if (items.empty()) {
            for (HWND child = GetWindow(window, GW_CHILD); child; child = GetWindow(child, GW_HWNDNEXT)) {
                RECT r{};
                GetWindowRect(child, &r);
                MapWindowPoints(nullptr, window, reinterpret_cast<POINT*>(&r), 2);
                items.push_back({GetDlgCtrlID(child), {MulDiv(r.left, DIALOG_WIDTH, normal.right),
                    MulDiv(r.top, DIALOG_HEIGHT, normal.bottom), MulDiv(r.right, DIALOG_WIDTH, normal.right),
                    MulDiv(r.bottom, DIALOG_HEIGHT, normal.bottom)}});
                if (GetWindowLongPtrW(child, GWL_STYLE) & WS_TABSTOP)
                    SetWindowSubclass(child, focus, 0, reinterpret_cast<DWORD_PTR>(this));
            }
        }
        MONITORINFO monitor{sizeof monitor, {}, {}, 0};
        if (!GetMonitorInfoW(MonitorFromWindow(window, MONITOR_DEFAULTTONEAREST), &monitor)) return;
        const auto& work = monitor.rcWork;
        const LONG frameX = outer.right - outer.left - client.right;
        const LONG frameY = outer.bottom - outer.top - client.bottom;
        const LONG w = std::min(normal.right + frameX, work.right - work.left - 24);
        const LONG h = std::min(normal.bottom + frameY, work.bottom - work.top - 24);
        const LONG x = std::clamp(outer.left, work.left, work.right - w);
        const LONG y = std::clamp(outer.top, work.top, work.bottom - h);
        SetWindowPos(window, nullptr, x, y, w, h, SWP_NOZORDER | SWP_NOACTIVATE);

        // A vertical scrollbar can reduce the width enough to need horizontal
        // scrolling too. Recheck both pages after the first pass.
        RECT minimum{0, 0, DialogLayout::minWidth, DialogLayout::minHeight};
        MapDialogRect(window, &minimum);
        for (int pass = 0; pass < 2; ++pass) {
            setRange(window, SB_HORZ, minimum.right);
            setRange(window, SB_VERT, minimum.bottom);
        }
        GetClientRect(window, &client);
        geometry = DialogLayout(MulDiv(client.right, DIALOG_WIDTH, normal.right),
                                MulDiv(client.bottom, DIALOG_HEIGHT, normal.bottom));
        place(window);
    }
};

struct Dialog {
    HWND window = nullptr;
    Settings settings{};
    bool unreadable = false, paused = false, fullscreen = false;
    std::unique_ptr<Canvas> preview;
    Layout layout;
    HFONT heading = nullptr;
    double elapsed = initialElapsed;
    Clock::time_point previous{}, nextFrame{};
    int region = -1;
    bool deviceShown = false;

    ~Dialog() {
        if (heading) DeleteObject(heading);
    }

    void text(int id, const wchar_t* caption) const {
        SetDlgItemTextW(window, id, caption);
    }

    void applyFonts() {
        LOGFONTW font{};
        const auto base = reinterpret_cast<HFONT>(SendMessageW(window, WM_GETFONT, 0, 0));
        if (!GetObjectW(base, sizeof font, &font)) return;
        const int row = std::abs(font.lfHeight) * 2;
        for (int id : {ID_PALETTE, ID_QUALITY}) {
            SendDlgItemMessageW(window, id, CB_SETITEMHEIGHT, 0, row);
            SendDlgItemMessageW(window, id, CB_SETITEMHEIGHT, static_cast<WPARAM>(-1), row);
        }
        font.lfHeight = MulDiv(font.lfHeight, 3, 2);
        font.lfWeight = FW_SEMIBOLD;
        HFONT updated = CreateFontIndirectW(&font);
        if (!updated) return;
        for (int id : {ID_REGION, ID_HEADING})
            SendDlgItemMessageW(window, id, WM_SETFONT, reinterpret_cast<WPARAM>(updated), TRUE);
        if (heading) DeleteObject(heading);
        heading = updated;
    }

    void showRate() const {
        wchar_t rate[32]{};
        const bool fine = settings.speed > minSpeed && settings.speed < 0.1;
        std::swprintf(rate, 32, fine ? L"%.3f\u00d7" : L"%.2f\u00d7", settings.speed);
        text(ID_RATE, rate);
    }

    void qualityNote() const {
        static constexpr const wchar_t* descriptions[]{
            L"1 sample per pixel, fewer iterations",
            L"1 sample per pixel, more iterations",
            L"2 samples per pixel",
            L"4 samples per pixel"
        };
        text(ID_QUALITY_INFO, descriptions[settings.quality]);
    }

    void syncControls() const {
        SendDlgItemMessageW(window, ID_PALETTE, CB_SETCURSEL, settings.palette, 0);
        SendDlgItemMessageW(window, ID_QUALITY, CB_SETCURSEL, settings.quality, 0);
        SendDlgItemMessageW(window, ID_SPEED, TBM_SETPOS, TRUE,
                            std::lround(speedToPosition(settings.speed) * sliderSteps));
        showRate();
        qualityNote();
    }

    void readSpeed() {
        const auto position = SendDlgItemMessageW(window, ID_SPEED, TBM_GETPOS, 0, 0);
        double speed = positionToSpeed(static_cast<double>(position) / sliderSteps);
        // Make familiar speeds easy to select even on a short physical slider.
        for (double mark : {0.1, 0.5, 1.0})
            if (std::abs(speed / mark - 1.0) < 0.015) speed = mark;
        settings.speed = speed;
        showRate();
    }

    void showRegion(int index) {
        if (index == region) return;
        region = index;
        text(ID_REGION, regions[index].name);
        const auto count = L"Region " + std::to_wstring(index + 1) + L" of " + std::to_wstring(regions.size());
        text(ID_REGION_NUMBER, count.c_str());
    }

    void startTimer() {
        nextFrame = previous = Clock::now();
        if (!SetTimer(window, renderTimer, 15, nullptr))
            throw std::runtime_error("Could not start the preview timer.");
    }

    void init(HWND dialog) {
        window = dialog;
        const auto icon = LoadIconW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(ID_APP));
        SendMessageW(window, WM_SETICON, ICON_BIG, reinterpret_cast<LPARAM>(icon));
        for (const auto& palette : palettes)
            SendDlgItemMessageW(window, ID_PALETTE, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(palette.name));
        for (const auto& quality : qualities)
            SendDlgItemMessageW(window, ID_QUALITY, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(quality.name));
        SendDlgItemMessageW(window, ID_SPEED, TBM_SETRANGE, FALSE, MAKELPARAM(0, sliderSteps));
        SendDlgItemMessageW(window, ID_SPEED, TBM_SETPAGESIZE, 0, 50);
        applyFonts();
        layout.fit(window);
        syncControls();
        showRegion(sample(elapsed).region);
        preview = std::make_unique<Canvas>(GetDlgItem(window, ID_CANVAS));
        if (unreadable)
            text(ID_DEVICE, L"Saved settings could not be read. Save to replace them with your choices.");
        startTimer();
    }

    void tick() {
        const auto now = Clock::now();
        if (fullscreen || !preview || IsIconic(window) || !IsWindowVisible(window)) {
            previous = now;
            return;
        }
        if (now < nextFrame) return;
        nextFrame += frameInterval;
        if (nextFrame < now) nextFrame = now + frameInterval;
        const std::chrono::duration<double> difference = now - previous;
        previous = now;
        if (!paused) elapsed += difference.count() * settings.speed;
        showRegion(sample(elapsed).region);
        try {
            preview->draw(elapsed, settings);
            if (!deviceShown && !unreadable) {
                const auto name = preview->device();
                if (!name.empty()) {
                    text(ID_DEVICE, (name + L"   \u00b7   Double precision").c_str());
                    deviceShown = true;
                }
            }
        } catch (const std::exception& error) {
            KillTimer(window, renderTimer);
            preview.reset();
            for (int id : {ID_PAUSE, ID_NEXT, ID_FULL}) EnableWindow(GetDlgItem(window, id), FALSE);
            SetDlgItemTextA(window, ID_FAILURE, error.what());
            ShowWindow(GetDlgItem(window, ID_FAILURE), SW_SHOW);
        }
    }

    void startFullscreen() {
        fullscreen = true;
        KillTimer(window, renderTimer);
        ShowWindow(window, SW_HIDE);
        try {
            const auto before = Clock::now();
            const auto reason = runSaver(nullptr, settings);
            // Make an unexpected early return diagnosable without ever
            // putting up a message box on the unattended saver desktop.
            if (!unreadable && Clock::now() - before < std::chrono::seconds(10)) {
                text(ID_DEVICE, (std::wstring(L"Full screen ended   \u00b7   ") + reason).c_str());
                deviceShown = true;
            } else {
                deviceShown = false;
            }
        } catch (const std::exception& error) {
            MessageBoxA(window, error.what(), "Mandelbrot Screen Saver", MB_ICONERROR);
        }
        ShowWindow(window, SW_SHOW);
        SetCursor(LoadCursorW(nullptr, IDC_ARROW));
        fullscreen = false;
        startTimer();
    }

    void command(int id, int event) {
        if (fullscreen) return;
        if (id == ID_PALETTE || id == ID_QUALITY) {
            if (event != CBN_SELCHANGE) return;
            const auto index = SendDlgItemMessageW(window, id, CB_GETCURSEL, 0, 0);
            if (index == CB_ERR) return;
            if (id == ID_PALETTE) settings.palette = static_cast<int>(index);
            else {
                settings.quality = static_cast<int>(index);
                qualityNote();
            }
            return;
        }
        switch (id) {
        case ID_DEFAULTS:
            settings = {};
            syncControls();
            break;
        case ID_PAUSE:
            paused = !paused;
            previous = Clock::now();
            text(id, paused ? L"Res&ume" : L"Pa&use");
            break;
        case ID_NEXT:
            elapsed = nextRegion(elapsed);
            showRegion(sample(elapsed).region);
            break;
        case ID_FULL:
            startFullscreen();
            break;
        case IDOK: {
            const auto result = saveSettings(settings);
            if (result != ERROR_SUCCESS) {
                const auto message = L"Could not save preferences for this account. Windows error "
                                     + std::to_wstring(result) + L".";
                MessageBoxW(window, message.c_str(), L"Mandelbrot Screen Saver", MB_ICONERROR);
                return;
            }
            EndDialog(window, IDOK);
            break;
        }
        case IDCANCEL:
            EndDialog(window, IDCANCEL);
            break;
        }
    }
};

void drawChoice(const DRAWITEMSTRUCT& item) {
    const bool theme = item.CtlID == ID_PALETTE;
    if (item.itemID >= (theme ? palettes.size() : qualities.size())) return;
    const auto name = theme ? palettes[item.itemID].name : qualities[item.itemID].name;
    const bool selected = item.itemState & ODS_SELECTED;
    const int background = selected ? COLOR_HIGHLIGHT : COLOR_WINDOW;
    const int foreground = selected ? COLOR_HIGHLIGHTTEXT : COLOR_WINDOWTEXT;
    const int saved = SaveDC(item.hDC);
    FillRect(item.hDC, &item.rcItem, GetSysColorBrush(background));
    SetBkMode(item.hDC, TRANSPARENT);
    SetTextColor(item.hDC, GetSysColor(foreground));
    RECT area = item.rcItem;
    const int height = area.bottom - area.top;
    const int padding = std::max(2, height / 4);
    const int step = std::min(height * 2 / 3, static_cast<int>(area.right - area.left) / 14);
    const int start = area.right - padding - 6 * step;
    if (theme && step > 2) {
        const auto& palette = palettes[item.itemID];
        for (int i = 0; i < 6; ++i) {
            const auto* rgb = &palette.stops[3 * i];
            SetDCBrushColor(item.hDC, RGB(rgb[0], rgb[1], rgb[2]));
            RECT swatch{start + i * step, area.top + padding,
                        start + (i + 1) * step - 1, area.bottom - padding};
            FillRect(item.hDC, &swatch, static_cast<HBRUSH>(GetStockObject(DC_BRUSH)));
        }
        area.right = start - padding;
    }
    area.left += padding;
    DrawTextW(item.hDC, name, -1, &area, DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS);
    if ((item.itemState & ODS_FOCUS) && !(item.itemState & ODS_NOFOCUSRECT))
        DrawFocusRect(item.hDC, &item.rcItem);
    RestoreDC(item.hDC, saved);
}

INT_PTR CALLBACK dialogProc(HWND window, UINT message, WPARAM wp, LPARAM lp) {
    auto dialog = reinterpret_cast<Dialog*>(GetWindowLongPtrW(window, DWLP_USER));
    try {
        if (message == WM_INITDIALOG) {
            dialog = reinterpret_cast<Dialog*>(lp);
            SetWindowLongPtrW(window, DWLP_USER, lp);
            dialog->init(window);
            return TRUE;
        }
        if (!dialog) return FALSE;
        switch (message) {
        case WM_TIMER:
            if (wp == renderTimer) dialog->tick();
            return TRUE;
        case WM_HSCROLL: case WM_VSCROLL:
            if (!lp)
                dialog->layout.scroll(window, message == WM_HSCROLL ? SB_HORZ : SB_VERT, LOWORD(wp));
            else if (reinterpret_cast<HWND>(lp) == GetDlgItem(window, ID_SPEED))
                dialog->readSpeed();
            return TRUE;
        case WM_MOUSEWHEEL: {
            const auto style = GetWindowLongPtrW(window, GWL_STYLE);
            if (!(style & (WS_HSCROLL | WS_VSCROLL))) return FALSE;
            const bool horizontal = !(style & WS_VSCROLL) || ((wp & MK_SHIFT) && (style & WS_HSCROLL));
            dialog->layout.scroll(window, horizontal ? SB_HORZ : SB_VERT, SB_ENDSCROLL,
                                  GET_WHEEL_DELTA_WPARAM(wp));
            return TRUE;
        }
        case WM_COMMAND:
            dialog->command(LOWORD(wp), HIWORD(wp));
            return TRUE;
        case WM_CLOSE:
            if (!dialog->fullscreen) EndDialog(window, IDCANCEL);
            return TRUE;
        case WM_DRAWITEM:
            if (wp != ID_PALETTE && wp != ID_QUALITY) return FALSE;
            drawChoice(*reinterpret_cast<const DRAWITEMSTRUCT*>(lp));
            return TRUE;
        case WM_CTLCOLORSTATIC: {
            const int id = GetDlgCtrlID(reinterpret_cast<HWND>(lp));
            const auto dc = reinterpret_cast<HDC>(wp);
            SetBkColor(dc, GetSysColor(COLOR_WINDOW));
            const bool muted = id == ID_DEVICE || id == ID_QUALITY_INFO || id == ID_REGION_NUMBER ||
                               id == ID_SLOW || id == ID_FAST;
            const auto fg = GetSysColor(COLOR_WINDOWTEXT), bg = GetSysColor(COLOR_WINDOW);
            const auto secondary = RGB((2 * GetRValue(fg) + GetRValue(bg)) / 3,
                                       (2 * GetGValue(fg) + GetGValue(bg)) / 3,
                                       (2 * GetBValue(fg) + GetBValue(bg)) / 3);
            SetTextColor(dc, muted ? secondary : fg);
            return reinterpret_cast<INT_PTR>(GetSysColorBrush(COLOR_WINDOW));
        }
        case WM_CTLCOLORDLG:
            return reinterpret_cast<INT_PTR>(GetSysColorBrush(COLOR_WINDOW));
        case WM_DISPLAYCHANGE:
        case WM_DPICHANGED:
            PostMessageW(window, refreshFonts, 0, 0);
            return FALSE; // The per-monitor aware dialog manager resizes children.
        case refreshFonts:
            dialog->applyFonts();
            dialog->layout.fit(window);
            return TRUE;
        case WM_DESTROY:
            KillTimer(window, renderTimer);
            SetWindowLongPtrW(window, DWLP_USER, 0);
            return FALSE;
        }
    } catch (const std::exception& error) {
        MessageBoxA(window, error.what(), "Mandelbrot Screen Saver", MB_ICONERROR);
        EndDialog(window, -1);
        return TRUE;
    }
    return FALSE;
}
} // namespace

int configure(HWND owner, Settings settings, bool unreadable) {
    Dialog dialog;
    dialog.settings = settings;
    dialog.unreadable = unreadable;
    const auto result = DialogBoxParamW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(ID_SETTINGS),
                                         owner, dialogProc, reinterpret_cast<LPARAM>(&dialog));
    return result == -1 ? 1 : 0;
}
} // namespace mb
