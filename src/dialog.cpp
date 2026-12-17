#include "saver.hpp"
#include "appearance.hpp"
#include "export.hpp"
#include "layout.hpp"

#include <commctrl.h>
#include <dwmapi.h>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <cwchar>
#include <stdexcept>
#include <vector>

namespace mb {
namespace {
constexpr int sliderSteps = 1000;
constexpr UINT_PTR renderTimer = 1;
constexpr UINT_PTR clipboardTimer = 2;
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
            const int width = r.right - r.left, height = r.bottom - r.top;
            SetWindowPos(child, nullptr, r.left, r.top, width, height, flags);
            if (item.id == ID_CANVAS) {
                RECT radius{0, 0, 14, 14};
                MapDialogRect(window, &radius);
                const int d = std::min(radius.right, radius.bottom);
                auto corners = CreateRoundRectRgn(0, 0, width + 1, height + 1, d, d);
                if (corners && !SetWindowRgn(child, corners, FALSE)) DeleteObject(corners);
            }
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
        if (msg == WM_MOUSEWHEEL && GetDlgCtrlID(child) == ID_LIST)
            return SendMessageW(GetParent(child), WM_MOUSEWHEEL, wp, lp);
        if (msg == WM_MOUSEMOVE && (GetWindowLongPtrW(child, GWL_STYLE) & BS_TYPEMASK) == BS_OWNERDRAW) {
            TRACKMOUSEEVENT track{sizeof track, TME_QUERY, child, 0};
            TrackMouseEvent(&track);
            if (!(track.dwFlags & TME_LEAVE)) {
                track.dwFlags = TME_LEAVE;
                TrackMouseEvent(&track);
                InvalidateRect(child, nullptr, FALSE);
            }
        }
        if (msg == WM_MOUSELEAVE) InvalidateRect(child, nullptr, FALSE);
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
    Appearance appearance;
    bool studio = false, thumbnailsAvailable = true;
    std::wstring zoom;
    double elapsed = initialElapsed;
    Clock::time_point previous{}, nextFrame{};
    int region = -1;
    bool deviceShown = false;

    void text(int id, const wchar_t* caption) const {
        SetDlgItemTextW(window, id, caption);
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

    void setSlider(int id, int position) const {
        const auto slider = GetDlgItem(window, id);
        if (position == SendMessageW(slider, TBM_GETPOS, 0, 0)) return;
        SendMessageW(slider, TBM_SETPOS, TRUE, position);
        // The standard trackbar invalidates only its thumb on some hosts.
        // Our filled portion changes along the entire length of the track.
        InvalidateRect(slider, nullptr, FALSE);
    }

    void syncControls() const {
        SendDlgItemMessageW(window, ID_PALETTE, CB_SETCURSEL, settings.palette, 0);
        SendDlgItemMessageW(window, ID_QUALITY, CB_SETCURSEL, settings.quality, 0);
        setSlider(ID_SPEED, std::lround(speedToPosition(settings.speed) * sliderSteps));
        showRate();
        qualityNote();
        for (int id : {ID_REPEAT, ID_CYCLE}) InvalidateRect(GetDlgItem(window, id), nullptr, TRUE);
        text(ID_START, (std::wstring(L"Start at   ") + regions[settings.place].name).c_str());
    }

    void readSpeed() {
        const auto position = SendDlgItemMessageW(window, ID_SPEED, TBM_GETPOS, 0, 0);
        double speed = positionToSpeed(static_cast<double>(position) / sliderSteps);
        // Make familiar speeds easy to select even on a short physical slider.
        for (double mark : {0.1, 0.5, 1.0})
            if (std::abs(speed / mark - 1.0) < 0.015) speed = mark;
        InvalidateRect(GetDlgItem(window, ID_SPEED), nullptr, FALSE);
        settings.speed = speed;
        showRate();
    }

    // Keep keyboard selection in the native list. The narrow vertical
    // trackbar scrolls by row, including the extra space for headings.
    void resizeScroll() const {
        const auto list = GetDlgItem(window, ID_LIST);
        const auto track = GetDlgItem(window, ID_LIST_SCROLL);
        RECT client{};
        GetClientRect(list, &client);
        int top = static_cast<int>(regions.size());
        int remaining = client.bottom;
        while (top > 0) {
            remaining -= static_cast<int>(SendMessageW(list, LB_GETITEMHEIGHT, top - 1, 0));
            if (remaining < 0) break;
            --top;
        }
        SendMessageW(track, TBM_SETRANGE, FALSE, MAKELPARAM(0, top));
        SendMessageW(track, TBM_SETPAGESIZE, 0, std::max(1, int(regions.size()) - top - 1));
        setSlider(ID_LIST_SCROLL, static_cast<int>(SendMessageW(list, LB_GETTOPINDEX, 0, 0)));
    }

    void scrollPlaces(int position) const {
        const auto maxTop = SendDlgItemMessageW(window, ID_LIST_SCROLL, TBM_GETRANGEMAX, 0, 0);
        position = std::clamp(position, 0, static_cast<int>(maxTop));
        SendDlgItemMessageW(window, ID_LIST, LB_SETTOPINDEX, position, 0);
        setSlider(ID_LIST_SCROLL, position);
        InvalidateRect(GetDlgItem(window, ID_LIST_SCROLL), nullptr, FALSE);
    }

    void panel(bool showStudio) {
        studio = showStudio;
        if (studio) {
            ShowWindow(GetDlgItem(window, ID_LIST), SW_HIDE);
            ShowWindow(GetDlgItem(window, ID_LIST_SCROLL), SW_HIDE);
        }
        for (int id : {ID_START, ID_REPEAT, ID_CYCLE, ID_PALETTE_LABEL, ID_PALETTE, ID_QUALITY_LABEL,
                       ID_QUALITY, ID_QUALITY_INFO, ID_SPEED_LABEL, ID_RATE, ID_SPEED, ID_SLOW, ID_FAST, ID_COPY})
            ShowWindow(GetDlgItem(window, id), studio ? SW_SHOWNA : SW_HIDE);
        if (!studio) {
            ShowWindow(GetDlgItem(window, ID_LIST), SW_SHOWNA);
            ShowWindow(GetDlgItem(window, ID_LIST_SCROLL), SW_SHOWNA);
            resizeScroll();
        }
        for (int id : {ID_PLACES, ID_STUDIO}) InvalidateRect(GetDlgItem(window, id), nullptr, TRUE);
    }

    void showRegion() {
        const auto view = sample(elapsed, settings);
        if (region != view.region) {
            region = view.region;
            text(ID_REGION, regions[region].name);
            SendDlgItemMessageW(window, ID_LIST, LB_SETCURSEL, region, 0);
            setSlider(ID_LIST_SCROLL, static_cast<int>(SendDlgItemMessageW(window, ID_LIST, LB_GETTOPINDEX, 0, 0)));
            zoom.clear();
        }
        const auto value = zoomText(wideSpan / view.span);
        if (value != zoom) {
            zoom = value;
            const std::wstring mode = settings.repeat ? L"  Repeat" : L"  Tour";
            const auto progress = zoom + L" zoom     \u00b7" + mode + L"   " +
                                  std::to_wstring(region + 1) + L" / " + std::to_wstring(regions.size());
            text(ID_REGION_NUMBER, progress.c_str());
        }
        const double fraction = std::fmod(elapsed, regionSeconds) / regionSeconds;
        setSlider(ID_TIMELINE, static_cast<int>(std::lround(fraction * sliderSteps)));
    }

    void selectPlace(int index, double time = 0.0) {
        settings.place = index;
        elapsed = time;
        previous = Clock::now();
        zoom.clear();
        text(ID_START, (std::wstring(L"Start at   ") + regions[index].name).c_str());
        showRegion();
    }

    void pause(bool stop) {
        paused = stop;
        previous = Clock::now();
        text(ID_PAUSE, paused ? L"Res&ume" : L"Pa&use");
        InvalidateRect(GetDlgItem(window, ID_PAUSE), nullptr, TRUE);
    }

    void seek() {
        const auto pos = SendDlgItemMessageW(window, ID_TIMELINE, TBM_GETPOS, 0, 0);
        const double fraction = static_cast<double>(pos) / sliderSteps;
        InvalidateRect(GetDlgItem(window, ID_TIMELINE), nullptr, FALSE);
        if (!paused) pause(true);
        // Seeking to the end stops just inside the selected place.
        selectPlace(region, std::min(0.999999, fraction) * regionSeconds);
    }

    void thumbnail() {
        const auto list = GetDlgItem(window, ID_LIST);
        const int first = std::max(0, static_cast<int>(SendMessageW(list, LB_GETTOPINDEX, 0, 0)));
        // Limit GPU readback to one new card per tick, visible cards first.
        for (int i = 0; i < static_cast<int>(regions.size()); ++i) {
            const int index = adjacent(first, i);
            if (appearance.hasThumbnail(index)) continue;
            try {
                appearance.loadThumbnail(*preview, index);
            } catch (const std::exception& error) {
                OutputDebugStringA(error.what());
                thumbnailsAvailable = false;
                return;
            }
            RECT row{};
            if (SendMessageW(list, LB_GETITEMRECT, index, reinterpret_cast<LPARAM>(&row)) != LB_ERR)
                InvalidateRect(list, &row, FALSE);
            return;
        }
    }

    void saveFrame() {
        if (!preview) return;
        KillTimer(window, renderTimer);
        try {
            RECT rect{};
            GetClientRect(preview->window(), &rect);
            if (!rect.right || !rect.bottom) throw std::runtime_error("Preview unavailable.");
            // Keep the preview composition, but compute a fresh high-resolution
            // image even when playback is using a low-resolution texture.
            const int width = std::max(1920L, rect.right);
            const int height = MulDiv(width, rect.bottom, rect.right);
            SetCursor(LoadCursorW(nullptr, IDC_WAIT));
            const auto pixels = preview->still(width, height, elapsed, settings);
            SetCursor(LoadCursorW(nullptr, IDC_ARROW));
            saveImage(window, width, height, pixels);
        } catch (const std::exception& error) {
            SetCursor(LoadCursorW(nullptr, IDC_ARROW));
            MessageBoxA(window, error.what(), "Save image", MB_ICONERROR);
        }
        startTimer();
    }

    void copyDetails() {
        const auto view = sample(elapsed, settings);
        wchar_t value[512]{};
        std::swprintf(value, 512, L"Mandelbrot  |  %ls\r\nZoom: %.12g x\r\nCentre (approx.): %.17g, %.17g"
                     L"\r\nPalette: %ls\r\nTime in place: %.3f s", regions[region].name,
                     wideSpan / view.span, view.real, view.imaginary, palettes[settings.palette].name,
                     std::fmod(elapsed, regionSeconds));
        const auto bytes = (std::wcslen(value) + 1) * sizeof(wchar_t);
        auto memory = GlobalAlloc(GMEM_MOVEABLE, bytes);
        if (memory) {
            if (auto data = GlobalLock(memory)) {
                std::memcpy(data, value, bytes);
                GlobalUnlock(memory);
                if (OpenClipboard(window)) {
                    if (EmptyClipboard() && SetClipboardData(CF_UNICODETEXT, memory)) memory = nullptr;
                    CloseClipboard();
                    if (!memory) {
                        text(ID_COPY, L"Copied to clipboard");
                        SetTimer(window, clipboardTimer, 1500, nullptr);
                        return;
                    }
                }
            }
            GlobalFree(memory);
        }
        MessageBoxW(window, L"Could not copy this view to the clipboard.", L"Mandelbrot", MB_ICONWARNING);
    }

    void startTimer() {
        nextFrame = previous = Clock::now();
        if (!SetTimer(window, renderTimer, 15, nullptr))
            throw std::runtime_error("Could not start the preview timer.");
    }

    void init(HWND dialog) {
        window = dialog;
        const BOOL dark = TRUE;
        DwmSetWindowAttribute(window, 20 /* DWMWA_USE_IMMERSIVE_DARK_MODE */, &dark, sizeof dark);
        const auto caption = Appearance::background;
        DwmSetWindowAttribute(window, 35 /* DWMWA_CAPTION_COLOR */, &caption, sizeof caption);
        const auto icon = LoadIconW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(ID_APP));
        SendMessageW(window, WM_SETICON, ICON_BIG, reinterpret_cast<LPARAM>(icon));
        for (const auto& palette : palettes)
            SendDlgItemMessageW(window, ID_PALETTE, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(palette.name));
        for (const auto& quality : qualities)
            SendDlgItemMessageW(window, ID_QUALITY, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(quality.name));
        SendDlgItemMessageW(window, ID_SPEED, TBM_SETRANGE, FALSE, MAKELPARAM(0, sliderSteps));
        SendDlgItemMessageW(window, ID_SPEED, TBM_SETPAGESIZE, 0, 50);
        SendDlgItemMessageW(window, ID_TIMELINE, TBM_SETRANGE, FALSE, MAKELPARAM(0, sliderSteps));
        SendDlgItemMessageW(window, ID_TIMELINE, TBM_SETPAGESIZE, 0, 50);
        for (const auto& place : regions)
            SendDlgItemMessageW(window, ID_LIST, LB_ADDSTRING, 0, reinterpret_cast<LPARAM>(place.name));
        appearance.scale(window);
        layout.fit(window);
        resizeScroll();
        syncControls();
        showRegion();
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
        showRegion();
        try {
            preview->draw(elapsed, settings);
            if (!studio && thumbnailsAvailable) thumbnail();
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
            for (int id : {ID_PAUSE, ID_NEXT, ID_FULL, ID_PREVIOUS, ID_IMAGE, ID_TIMELINE})
                EnableWindow(GetDlgItem(window, id), FALSE);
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
            const auto reason = runSaver(nullptr, settings, elapsed);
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
            if (event == CBN_CLOSEUP) InvalidateRect(GetDlgItem(window, id), nullptr, FALSE);
            if (event != CBN_SELCHANGE) return;
            const auto index = SendDlgItemMessageW(window, id, CB_GETCURSEL, 0, 0);
            if (index == CB_ERR) return;
            InvalidateRect(GetDlgItem(window, id), nullptr, FALSE);
            if (id == ID_PALETTE) settings.palette = static_cast<int>(index);
            else {
                settings.quality = static_cast<int>(index);
                qualityNote();
            }
            return;
        }
        switch (id) {
        case ID_PLACES: case ID_STUDIO:
            panel(id == ID_STUDIO);
            break;
        case ID_LIST:
            if (event == LBN_SELCHANGE) {
                const auto index = SendDlgItemMessageW(window, id, LB_GETCURSEL, 0, 0);
                if (index != LB_ERR) selectPlace(static_cast<int>(index));
            }
            break;
        case ID_REPEAT:
            settings.repeat = !settings.repeat;
            selectPlace(region, std::fmod(elapsed, regionSeconds));
            InvalidateRect(GetDlgItem(window, id), nullptr, TRUE);
            break;
        case ID_CYCLE:
            settings.cycleColours = !settings.cycleColours;
            InvalidateRect(GetDlgItem(window, id), nullptr, TRUE);
            break;
        case ID_COPY:
            copyDetails();
            break;
        case ID_IMAGE:
            saveFrame();
            break;
        case ID_DEFAULTS:
            settings = {};
            selectPlace(settings.place);
            syncControls();
            break;
        case ID_PAUSE:
            pause(!paused);
            break;
        case ID_PREVIOUS: case ID_NEXT:
            selectPlace(adjacent(region, id == ID_NEXT ? 1 : -1));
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
            if (wp == clipboardTimer) {
                KillTimer(window, clipboardTimer);
                dialog->text(ID_COPY, L"Copy view details");
            }
            return TRUE;
        case WM_HSCROLL: case WM_VSCROLL:
            if (!lp)
                dialog->layout.scroll(window, message == WM_HSCROLL ? SB_HORZ : SB_VERT, LOWORD(wp));
            else if (reinterpret_cast<HWND>(lp) == GetDlgItem(window, ID_SPEED))
                dialog->readSpeed();
            else if (reinterpret_cast<HWND>(lp) == GetDlgItem(window, ID_TIMELINE))
                dialog->seek();
            else if (reinterpret_cast<HWND>(lp) == GetDlgItem(window, ID_LIST_SCROLL))
                dialog->scrollPlaces(static_cast<int>(SendDlgItemMessageW(window, ID_LIST_SCROLL, TBM_GETPOS, 0, 0)));
            return TRUE;
        case WM_MOUSEWHEEL: {
            RECT list{};
            GetWindowRect(GetDlgItem(window, ID_LIST), &list);
            const POINT cursor{static_cast<short>(LOWORD(lp)), static_cast<short>(HIWORD(lp))};
            if (!dialog->studio && PtInRect(&list, cursor)) {
                const auto top = SendDlgItemMessageW(window, ID_LIST, LB_GETTOPINDEX, 0, 0);
                dialog->scrollPlaces(static_cast<int>(top) - MulDiv(GET_WHEEL_DELTA_WPARAM(wp), 3, WHEEL_DELTA));
                return TRUE;
            }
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
            dialog->appearance.draw(*reinterpret_cast<const DRAWITEMSTRUCT*>(lp), dialog->settings,
                                    dialog->studio, dialog->paused);
            return TRUE;
        case WM_NOTIFY: {
            const auto header = reinterpret_cast<const NMHDR*>(lp);
            if (header->code != NM_CUSTOMDRAW ||
                (header->idFrom != ID_SPEED && header->idFrom != ID_TIMELINE && header->idFrom != ID_LIST_SCROLL)) return FALSE;
            const auto draw = reinterpret_cast<const NMCUSTOMDRAW*>(lp);
            if (draw->dwDrawStage != CDDS_PREPAINT) return FALSE;
            dialog->appearance.slider(*draw);
            SetWindowLongPtrW(window, DWLP_MSGRESULT, CDRF_SKIPDEFAULT);
            return TRUE;
        }
        case WM_CTLCOLORLISTBOX: case WM_CTLCOLORSTATIC: {
            const int id = GetDlgCtrlID(reinterpret_cast<HWND>(lp));
            const auto dc = reinterpret_cast<HDC>(wp);
            SetBkColor(dc, Appearance::background);
            const bool muted = id == ID_QUALITY_INFO || id == ID_SLOW || id == ID_FAST;
            const bool accent = id == ID_RATE || id == ID_START;
            SetTextColor(dc, accent ? Appearance::teal : muted ? Appearance::muted : Appearance::text);
            return reinterpret_cast<INT_PTR>(dialog->appearance.brush);
        }
        case WM_CTLCOLORDLG:
            return reinterpret_cast<INT_PTR>(dialog->appearance.brush);
        case WM_DISPLAYCHANGE:
        case WM_DPICHANGED:
            PostMessageW(window, refreshFonts, 0, 0);
            return FALSE; // The per-monitor aware dialog manager resizes children.
        case refreshFonts:
            dialog->appearance.scale(window);
            dialog->layout.fit(window);
            dialog->resizeScroll();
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
