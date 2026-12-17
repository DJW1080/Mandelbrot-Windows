#include "appearance.hpp"
#include "aurora.hpp"
#include "resource.h"

#include <objidl.h>
#include <gdiplus.h>

#include <algorithm>
#include <cmath>
#include <cwchar>
#include <stdexcept>

namespace mb {
namespace {
using namespace Gdiplus;

void fill(HDC dc, RECT r, COLORREF colour) {
    SetDCBrushColor(dc, colour);
    FillRect(dc, &r, static_cast<HBRUSH>(GetStockObject(DC_BRUSH)));
}

void label(HDC dc, const wchar_t* value, RECT r, COLORREF colour, UINT flags = DT_LEFT | DT_NOPREFIX) {
    SetTextColor(dc, colour);
    DrawTextW(dc, value, -1, &r, DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS | flags);
}

Color rgb(COLORREF c) {
    return Color(GetRValue(c), GetGValue(c), GetBValue(c));
}

void rounded(GraphicsPath& path, RECT r, int radius) {
    const int d = std::min({2 * radius, int(r.right - r.left - 1), int(r.bottom - r.top - 1)});
    if (d < 2) {
        path.AddRectangle(Rect(r.left, r.top, r.right - r.left, r.bottom - r.top));
        return;
    }
    const int x = r.right - d - 1, y = r.bottom - d - 1;
    path.AddArc(int(r.left), int(r.top), d, d, 180, 90);
    path.AddArc(x, int(r.top), d, d, 270, 90);
    path.AddArc(x, y, d, d, 0, 90);
    path.AddArc(int(r.left), y, d, d, 90, 90);
    path.CloseFigure();
}

void tile(HDC dc, RECT r, int radius, COLORREF left, COLORREF right, COLORREF edge = CLR_INVALID) {
    if (r.right <= r.left || r.bottom <= r.top) return;
    Graphics g(dc);
    g.SetSmoothingMode(SmoothingModeAntiAlias);
    GraphicsPath path;
    rounded(path, r, radius);
    LinearGradientBrush brush(Point(r.left, 0), Point(r.right, 0), rgb(left), rgb(right));
    g.FillPath(&brush, &path);
    if (edge != CLR_INVALID) {
        Pen pen(rgb(edge));
        g.DrawPath(&pen, &path);
    }
}

// The glyphs use the same 24-unit grid at every DPI.
void glyph(HDC dc, int id, int x, int y, int size, COLORREF ink, bool paused = false) {
    Graphics g(dc);
    g.SetSmoothingMode(SmoothingModeAntiAlias);
    g.TranslateTransform(REAL(x), REAL(y));
    g.ScaleTransform(size / 24.f, size / 24.f);
    g.TranslateTransform(-12, -12);
    Pen pen(rgb(ink), 1.8f);
    pen.SetLineCap(LineCapRound, LineCapRound, DashCapRound);
    pen.SetLineJoin(LineJoinRound);
    SolidBrush brush(rgb(ink));
    auto line = [&](int x1, int y1, int x2, int y2) { g.DrawLine(&pen, x1, y1, x2, y2); };
    switch (id) {
    case IDOK:
        line(4, 12, 10, 18); line(10, 18, 20, 6);
        break;
    case ID_DEFAULTS:
        g.DrawArc(&pen, 4, 4, 16, 16, 205, 288);
        line(3, 4, 3, 10); line(3, 10, 9, 10);
        break;
    case ID_COPY:
        g.DrawRectangle(&pen, 8, 8, 12, 13);
        line(4, 15, 4, 3); line(4, 3, 15, 3);
        break;
    case ID_FULL:
        for (int a : {-1, 1}) for (int b : {-1, 1}) {
            line(12+4*a, 12+9*b, 12+9*a, 12+9*b);
            line(12+9*a, 12+9*b, 12+9*a, 12+4*b);
        }
        break;
    case ID_IMAGE:
        line(12, 3, 12, 15); line(7, 10, 12, 15); line(12, 15, 17, 10);
        line(3, 15, 3, 20); line(3, 20, 21, 20); line(21, 20, 21, 15);
        break;
    case ID_PLACES: {
        g.DrawEllipse(&pen, 2, 2, 20, 20);
        const Point outline[]{{16, 8}, {13, 13}, {8, 16}, {11, 11}};
        g.DrawPolygon(&pen, outline, 4);
        break;
    }
    case ID_STUDIO:
        for (int i : {6, 12, 18}) {
            const int p = i == 12 ? 15 : 8;
            line(3, i, p-2, i); line(p+2, i, 21, i);
            g.DrawEllipse(&pen, p-2, i-2, 4, 4);
        }
        break;
    case ID_DEVICE:
        g.DrawRectangle(&pen, 5, 5, 14, 14);
        g.DrawRectangle(&pen, 9, 9, 6, 6);
        for (int i : {8, 12, 16}) {
            line(2, i, 5, i); line(19, i, 22, i);
            line(i, 2, i, 5); line(i, 19, i, 22);
        }
        break;
    case ID_NEXT: case ID_PREVIOUS: {
        const int d = id == ID_NEXT ? 1 : -1;
        const Point triangle[]{{12-7*d, 5}, {12+4*d, 12}, {12-7*d, 19}};
        g.FillPolygon(&brush, triangle, 3);
        line(12+7*d, 6, 12+7*d, 18);
        break;
    }
    case ID_PAUSE:
        if (paused) {
            const Point triangle[]{{6, 3}, {21, 12}, {6, 21}};
            g.FillPolygon(&brush, triangle, 3);
        } else {
            g.FillRectangle(&brush, 5, 4, 5, 16);
            g.FillRectangle(&brush, 14, 4, 5, 16);
        }
        break;
    }
}

void choice(const DRAWITEMSTRUCT& item) {
    const bool theme = item.CtlID == ID_PALETTE;
    if (item.itemID >= (theme ? palettes.size() : qualities.size())) return;
    const auto name = theme ? palettes[item.itemID].name : qualities[item.itemID].name;
    const auto dc = item.hDC;
    RECT area = item.rcItem;
    fill(dc, area, item.itemState & ODS_SELECTED ? Appearance::active : Appearance::panel);
    const int height = area.bottom - area.top;
    const int padding = std::max(2, height / 4);
    const int step = std::min(height * 2 / 3, static_cast<int>(area.right - area.left) / 14);
    const int start = area.right - padding - 6 * step;
    if (theme && step > 2) {
        const auto& palette = palettes[item.itemID];
        for (int i = 0; i < 6; ++i) {
            const auto* c = &palette.stops[3 * i];
            const auto colour = RGB(c[0], c[1], c[2]);
            tile(dc, {start + i * step, area.top + padding, start + (i + 1) * step - 2,
                      area.bottom - padding}, step / 2, colour, colour);
        }
        area.right = start - padding;
    }
    area.left += padding;
    label(dc, name, area, Appearance::text);
}

// The thumb represents the fraction of places visible. Track the pointer
// against that same geometry, including grabs near either end of the thumb.
struct ScrollThumb {
    int last, length, travel, top;
    ScrollThumb(HWND track, int height) {
        last = static_cast<int>(SendMessageW(track, TBM_GETRANGEMAX, 0, 0));
        const int count = static_cast<int>(regions.size());
        const int pos = static_cast<int>(SendMessageW(track, TBM_GETPOS, 0, 0));
        length = MulDiv(height, count - last, count);
        travel = height - length;
        top = last ? MulDiv(pos, travel, last) : 0;
    }
};

LRESULT CALLBACK scrollProc(HWND window, UINT message, WPARAM wp, LPARAM lp, UINT_PTR, DWORD_PTR) {
    if (message == WM_LBUTTONDOWN || message == WM_LBUTTONDBLCLK ||
        (message == WM_MOUSEMOVE && GetCapture() == window)) {
        RECT area{};
        GetClientRect(window, &area);
        const ScrollThumb thumb(window, area.bottom);
        const int y = static_cast<short>(HIWORD(lp));
        if (message != WM_MOUSEMOVE) {
            int offset = y - thumb.top;
            if (offset < 0 || offset >= thumb.length) offset = thumb.length / 2;
            SetWindowLongPtrW(window, GWLP_USERDATA, offset);
            SetCapture(window);
        }
        const int delta = y - static_cast<int>(GetWindowLongPtrW(window, GWLP_USERDATA));
        const int pos = thumb.travel ? MulDiv(std::clamp(delta, 0, thumb.travel), thumb.last, thumb.travel) : 0;
        SendMessageW(window, TBM_SETPOS, TRUE, pos);
        SendMessageW(GetParent(window), WM_VSCROLL, MAKEWPARAM(TB_THUMBTRACK, pos),
                     reinterpret_cast<LPARAM>(window));
        return 0;
    }
    if (message == WM_LBUTTONUP && GetCapture() == window) {
        ReleaseCapture();
        return 0;
    }
    return DefSubclassProc(window, message, wp, lp);
}

// Style only the closed field. Windows retains the dropdown, selection,
// type-ahead, keyboard navigation and accessibility of the combo box.
LRESULT CALLBACK comboProc(HWND window, UINT message, WPARAM wp, LPARAM lp, UINT_PTR, DWORD_PTR) {
    if (message == WM_ERASEBKGND) return TRUE;
    if (message == WM_PAINT || message == WM_PRINTCLIENT) {
        PAINTSTRUCT paint{};
        const auto dc = message == WM_PAINT ? BeginPaint(window, &paint) : reinterpret_cast<HDC>(wp);
        const int saved = SaveDC(dc);
        SetBkMode(dc, TRANSPARENT);
        SelectObject(dc, reinterpret_cast<HFONT>(SendMessageW(window, WM_GETFONT, 0, 0)));
        RECT r{};
        GetClientRect(window, &r);
        const int mid = r.bottom / 2;
        const bool focus = GetFocus() == window;
        fill(dc, r, Appearance::background);
        tile(dc, r, mid/2, Appearance::panel, Appearance::panel, focus ? Appearance::teal : Appearance::edge);
        DRAWITEMSTRUCT field{};
        field.hDC = dc;
        field.CtlID = GetDlgCtrlID(window);
        field.itemID = static_cast<UINT>(SendMessageW(window, CB_GETCURSEL, 0, 0));
        field.rcItem = {mid / 3, 2, r.right - 2 * mid, r.bottom - 2};
        choice(field);
        {
            Graphics g(dc);
            g.SetSmoothingMode(SmoothingModeAntiAlias);
            Pen pen(rgb(Appearance::lilac), std::max(1.5f, mid / 10.f));
            const int x = r.right - mid, d = mid / 3;
            g.DrawLine(&pen, x-d, mid-d/2, x, mid+d/2);
            g.DrawLine(&pen, x, mid+d/2, x+d, mid-d/2);
        }
        RestoreDC(dc, saved);
        if (message == WM_PAINT) EndPaint(window, &paint);
        return 0;
    }
    const auto result = DefSubclassProc(window, message, wp, lp);
    if (message == WM_SETFOCUS || message == WM_KILLFOCUS || message == CB_SETCURSEL)
        InvalidateRect(window, nullptr, FALSE);
    return result;
}
} // namespace

std::wstring zoomText(double magnification) {
    wchar_t number[48]{};
    if (magnification < 1e6) {
        std::swprintf(number, 48, magnification < 10 ? L"%.2f" :
                                  magnification < 100 ? L"%.1f" : L"%.0f", magnification);
        std::wstring value(number);
        if (value.find(L'.') != std::wstring::npos) {
            while (value.back() == L'0') value.pop_back();
            if (value.back() == L'.') value.pop_back();
        } else if (value.size() > 3) value.insert(value.size() - 3, 1, L',');
        return value + L"\u00d7";
    }
    int exponent = static_cast<int>(std::floor(std::log10(magnification)));
    double mantissa = std::round(magnification / std::pow(10., exponent) * 100) / 100;
    if (mantissa >= 10) {
        ++exponent;
        mantissa = 1;
    }
    std::swprintf(number, 48, L"%.3g \u00d7 10", mantissa);
    std::wstring value = mantissa == 1 ? L"10" : number;
    for (wchar_t digit : std::to_wstring(exponent))
        value += L"\u2070\u00b9\u00b2\u00b3\u2074\u2075\u2076\u2077\u2078\u2079"[digit - L'0'];
    return value + L"\u00d7";
}

Appearance::Appearance() {
    GdiplusStartupInput init;
    if (GdiplusStartup(&token, &init, nullptr) != Ok)
        throw std::runtime_error("Windows could not initialise the settings graphics.");
}

Appearance::~Appearance() {
    for (auto font : {heading, title, bold, small, regular, exponent}) if (font) DeleteObject(font);
    if (brush) DeleteObject(brush);
    GdiplusShutdown(token);
}

void Appearance::scale(HWND window) {
    LOGFONTW font{};
    const auto base = reinterpret_cast<HFONT>(SendMessageW(window, WM_GETFONT, 0, 0));
    if (!GetObjectW(base, sizeof font, &font)) return;
    em = std::abs(font.lfHeight);
    SetWindowSubclass(GetDlgItem(window, ID_LIST_SCROLL), scrollProc, 0, 0);
    for (int id : {ID_PALETTE, ID_QUALITY}) {
        SetWindowSubclass(GetDlgItem(window, id), comboProc, 1, 0);
        SendDlgItemMessageW(window, id, CB_SETITEMHEIGHT, 0, 2 * em);
        SendDlgItemMessageW(window, id, CB_SETITEMHEIGHT, static_cast<WPARAM>(-1), 2 * em);
    }
    for (size_t i = 0; i < regions.size(); ++i) {
        const int row = std::min(255, 13 * em / 2 + (regions[i].section ? 5 * em / 2 : 0));
        SendDlgItemMessageW(window, ID_LIST, LB_SETITEMHEIGHT, i, row);
    }
    auto update = [&](HFONT& target, int size, int weight) {
        font.lfHeight = -size;
        font.lfWeight = weight;
        font.lfQuality = CLEARTYPE_QUALITY;
        HFONT created = CreateFontIndirectW(&font);
        if (!created) return;
        if (target) DeleteObject(target);
        target = created;
    };
    update(small, MulDiv(em, 11, 12), FW_SEMIBOLD);
    update(regular, MulDiv(em, 13, 12), FW_NORMAL);
    update(exponent, MulDiv(em, 9, 12), FW_SEMIBOLD);
    update(bold, MulDiv(em, 7, 6), FW_SEMIBOLD);
    update(heading, MulDiv(em, 11, 6), FW_SEMIBOLD);
    update(title, MulDiv(em, 13, 6), FW_BOLD);
    SendDlgItemMessageW(window, ID_REGION, WM_SETFONT, reinterpret_cast<WPARAM>(heading), TRUE);
    for (int id : {ID_PALETTE_LABEL, ID_QUALITY_LABEL, ID_SPEED_LABEL, ID_REGION_NUMBER, ID_START})
        SendDlgItemMessageW(window, id, WM_SETFONT, reinterpret_cast<WPARAM>(regular), TRUE);
}

void Appearance::header(const DRAWITEMSTRUCT& item) const {
    static const Aurora sky;
    const auto dc = item.hDC;
    const RECT r = item.rcItem;
    const int h = r.bottom - r.top, cy = h / 2;
    BITMAPINFO info{};
    info.bmiHeader.biSize = sizeof info.bmiHeader;
    info.bmiHeader.biWidth = Aurora::width;
    info.bmiHeader.biHeight = -Aurora::height;
    info.bmiHeader.biPlanes = 1;
    info.bmiHeader.biBitCount = 32;
    SetStretchBltMode(dc, HALFTONE);
    SetBrushOrgEx(dc, 0, 0, nullptr);
    StretchDIBits(dc, 0, 0, r.right, h, 0, 0, Aurora::width, Aurora::height,
                  sky.pixels.data(), &info, DIB_RGB_COLORS, SRCCOPY);

    const int x = 2 * em, side = std::min(4 * em, h - em);
    {
        Graphics g(dc);
        g.SetSmoothingMode(SmoothingModeAntiAlias);
        g.TranslateTransform(REAL(x), REAL(cy - side / 2));
        g.ScaleTransform(side / 48.f, side / 48.f);
        LinearGradientBrush glow(Point(16, 3), Point(33, 44), rgb(teal), Color(150, 120, 255));
        // A miniature cardioid with satellite bulbs, drawn at the display DPI.
        GraphicsPath mark;
        mark.AddBezier(43, 24, 53, 3, 17, 4, 17, 24);
        mark.AddBezier(17, 24, 17, 44, 53, 45, 43, 24);
        g.FillPath(&glow, &mark);
        g.FillEllipse(&glow, 6, 18, 12, 12);
        g.FillEllipse(&glow, 23, 3, 8, 8);
        g.FillEllipse(&glow, 23, 37, 8, 8);
        g.FillEllipse(&glow, 0, 22, 5, 5);
    }
    const int left = x + side + em;
    SelectObject(dc, title);
    label(dc, L"Mandelbrot", {left, cy - 2 * em, r.right, cy + em / 2}, text);
    SelectObject(dc, small);
    SetTextCharacterExtra(dc, std::max(1, em / 6));
    label(dc, L"SCREEN SAVER", {left + 1, cy + em / 2, r.right, cy + 2 * em}, teal);
}

void Appearance::loadThumbnail(Canvas& canvas, int index) {
    Settings settings;
    settings.place = index;
    settings.quality = 1;
    auto pixels = canvas.still(width, height, 0, settings);
    // Both OpenGL and positive-height DIBs start on the bottom row.
    for (size_t i = 0; i < pixels.size(); i += 4) std::swap(pixels[i], pixels[i + 2]);
    thumbnails[index] = std::move(pixels);
}

// Some Windows fallback fonts only have superscript 1, 2 and 3. Draw
// raised digits explicitly so even 10^100 stays legible in those fonts.
void Appearance::zoomLabel(HDC dc, const std::wstring& caption, RECT r, COLORREF ink) const {
    const std::wstring digits = L"\u2070\u00b9\u00b2\u00b3\u2074\u2075\u2076\u2077\u2078\u2079";
    auto i = caption.find_first_of(digits);
    if (i == std::wstring::npos) {
        label(dc, caption.c_str(), r, ink);
        return;
    }
    auto part = [&](const std::wstring& value, RECT box) {
        label(dc, value.c_str(), box, ink);
        DrawTextW(dc, value.c_str(), -1, &box, DT_SINGLELINE | DT_CALCRECT | DT_NOPREFIX);
        r.left = box.right;
    };
    part(caption.substr(0, i), r);
    std::wstring power;
    while (i < caption.size() && digits.find(caption[i]) != std::wstring::npos)
        power += static_cast<wchar_t>(L'0' + digits.find(caption[i++]));
    const auto original = SelectObject(dc, exponent);
    RECT raised = r;
    OffsetRect(&raised, 0, -em / 3);
    part(power, raised);
    SelectObject(dc, original);
    label(dc, caption.c_str()+i, r, ink);
}

void Appearance::place(const DRAWITEMSTRUCT& item) const {
    const auto dc = item.hDC;
    RECT r = item.rcItem;
    fill(dc, r, background);
    if (item.itemID >= regions.size()) return;
    const auto& place = regions[item.itemID];
    const bool selected = item.itemState & ODS_SELECTED;
    const int pad = em;
    r.right -= em / 2;
    if (place.section) {
        SelectObject(dc, small);
        SetTextCharacterExtra(dc, std::max(1, em / 10));
        const int bottom = r.top + 5 * em / 2;
        RECT line{r.left + 3, r.top, r.right, bottom};
        label(dc, place.section, line, lilac);
        DrawTextW(dc, place.section, -1, &line, DT_SINGLELINE | DT_CALCRECT);
        SetTextCharacterExtra(dc, 0);
        const int y = (r.top + bottom) / 2;
        fill(dc, {line.right + pad, y, r.right, y+1}, edge);
        r.top = bottom;
    }
    r.bottom -= em / 3;
    if (selected)
        tile(dc, r, em, RGB(22, 58, 72), RGB(28, 36, 71),
             item.itemState & ODS_FOCUS ? teal : RGB(61, 190, 181));
    const auto& pixels = thumbnails[item.itemID];
    const int mid = (r.top + r.bottom) / 2;
    const int w = 8 * em, h = w * height / width;
    if (!pixels.empty()) {
        BITMAPINFO info{};
        info.bmiHeader.biSize = sizeof info.bmiHeader;
        info.bmiHeader.biWidth = width;
        info.bmiHeader.biHeight = height;
        info.bmiHeader.biPlanes = 1;
        info.bmiHeader.biBitCount = 32;
        const int saved = SaveDC(dc);
        const int x = r.left + pad, y = mid - h / 2;
        auto clip = CreateRoundRectRgn(x, y, x+w+1, y+h+1, em, em);
        if (clip) {
            ExtSelectClipRgn(dc, clip, RGN_AND);
            DeleteObject(clip);
        }
        SetStretchBltMode(dc, HALFTONE);
        SetBrushOrgEx(dc, 0, 0, nullptr);
        StretchDIBits(dc, x, y, w, h, 0, 0, width, height, pixels.data(), &info, DIB_RGB_COLORS, SRCCOPY);
        RestoreDC(dc, saved);
    }
    r.left += 2 * pad + w;
    r.right -= pad;
    if (selected) glyph(dc, IDOK, r.right - em / 2, mid - 7 * em / 4, em * 3 / 2, teal);
    SelectObject(dc, bold);
    label(dc, place.name, {r.left, mid - 5 * em / 2, r.right - (selected ? 2*em : 0), mid - em},
          selected ? teal : text);
    RECT description{r.left, mid - em, r.right, mid + 5 * em / 4};
    SelectObject(dc, reinterpret_cast<HFONT>(SendMessageW(item.hwndItem, WM_GETFONT, 0, 0)));
    SetTextColor(dc, muted);
    RECT bounds = description;
    DrawTextW(dc, place.description, -1, &bounds, DT_NOPREFIX | DT_WORDBREAK | DT_CALCRECT);
    description.top += std::max(0L, (description.bottom - bounds.bottom) / 2);
    DrawTextW(dc, place.description, -1, &description, DT_NOPREFIX | DT_WORDBREAK | DT_END_ELLIPSIS);
    SelectObject(dc, small);
    zoomLabel(dc, zoomText(wideSpan / place.startSpan) + L" zoom",
          {r.left, mid + 5 * em / 4, r.right, mid + 5 * em / 2}, selected ? teal : lilac);
}

void Appearance::button(const DRAWITEMSTRUCT& item, const Settings& settings, bool studio, bool paused) const {
    const int id = item.CtlID;
    const auto dc = item.hDC;
    RECT r = item.rcItem;
    const bool tab = id == ID_PLACES || id == ID_STUDIO;
    const bool selected = (id == ID_PLACES && !studio) || (id == ID_STUDIO && studio);
    const bool disabled = item.itemState & ODS_DISABLED;
    const bool down = item.itemState & ODS_SELECTED;
    const bool toggle = id == ID_REPEAT || id == ID_CYCLE;
    const bool on = (id == ID_REPEAT && settings.repeat) || (id == ID_CYCLE && settings.cycleColours);
    POINT cursor{};
    const bool hover = GetCursorPos(&cursor) && WindowFromPoint(cursor) == item.hwndItem && !disabled;
    const int cx = (r.left+r.right)/2, cy = (r.top+r.bottom)/2;
    const int radius = 3 * em / 4;
    const auto surface = down ? active : hover ? RGB(40, 45, 80) : panel;
    const auto mint = down ? RGB(63, 188, 173) : hover ? RGB(148, 255, 234) : teal;
    const auto primary = id == IDOK || id == ID_PAUSE;
    const auto ink = disabled ? muted : primary ? background : selected ? teal : text;
    fill(dc, r, background);
    if (id == ID_PREVIOUS || id == ID_NEXT || id == ID_PAUSE) {
        const int a = std::min(cy - 2, id == ID_PAUSE ? 2 * em : em * 3 / 2);
        if (primary && !disabled)
            tile(dc, {cx-a-4, cy-a-4, cx+a+5, cy+a+5}, a+4, RGB(17, 53, 69), RGB(37, 36, 76));
        const COLORREF left = primary && !disabled ? mint : surface;
        tile(dc, {cx-a, cy-a, cx+a+1, cy+a+1}, a, left,
             primary && !disabled ? RGB(111, 214, 246) : left);
        glyph(dc, id, cx, cy, primary ? em * 2 : em * 3 / 2, ink, paused);
        return;
    }
    if (tab) {
        RECT track = r;
        if (id == ID_PLACES) track.right += em;
        else track.left -= em;
        tile(dc, track, radius, panel, panel);
        InflateRect(&r, -3, -3);
        if (selected) tile(dc, r, radius-2, RGB(33, 69, 85), active);
        else if (hover) tile(dc, r, radius-2, surface, surface);
    } else if (primary) {
        tile(dc, r, radius, mint, hover ? RGB(144, 239, 242) : RGB(95, 222, 237));
    } else if (toggle) {
        const int a = em * 3 / 4, x = r.right - 2 * a - 2;
        if (hover) tile(dc, r, radius, panel, panel);
        tile(dc, {x-2*a, cy-a, x+2*a+1, cy+a+1}, a, on ? teal : edge, on ? teal : edge);
        const int k = x + (on ? a : -a);
        const int b = a - 2;
        tile(dc, {k-b, cy-b, k+b+1, cy+b+1}, b, on ? background : text, on ? background : text);
    } else if (id != ID_DEFAULTS || hover || down) {
        tile(dc, r, radius, surface, surface, hover ? lilac : edge);
    }
    wchar_t caption[80]{};
    GetWindowTextW(item.hwndItem, caption, 80);
    SelectObject(dc, primary || (tab && selected) ? bold : regular);
    if (!toggle && id != IDCANCEL) {
        RECT measured{};
        DrawTextW(dc, caption, -1, &measured, DT_SINGLELINE | DT_CALCRECT);
        const int icon = em * 3 / 2, gap = 2 * em / 3;
        if (measured.right + icon + gap <= r.right - r.left - em / 2) {
            glyph(dc, id, cx - (measured.right + gap) / 2, cy, icon,
                  primary ? ink : selected ? teal : disabled ? edge : lilac);
            r.left += icon + gap;
        }
    }
    label(dc, caption, r, ink, (toggle ? DT_LEFT : DT_CENTER) | (item.itemState & ODS_NOACCEL ? DT_HIDEPREFIX : 0));
}

void Appearance::draw(const DRAWITEMSTRUCT& item, const Settings& settings, bool studio, bool paused) const {
    const auto dc = item.hDC;
    const int saved = SaveDC(dc);
    SetBkMode(dc, TRANSPARENT);
    if (item.CtlID == ID_HEADING) header(item);
    else if (item.CtlID == ID_DIVIDER) fill(dc, item.rcItem, edge);
    else if (item.CtlID == ID_REGION_NUMBER) {
        fill(dc, item.rcItem, background);
        SelectObject(dc, regular);
        wchar_t value[128]{};
        GetWindowTextW(item.hwndItem, value, 128);
        zoomLabel(dc, value, item.rcItem, teal);
    } else if (item.CtlID == ID_DEVICE) {
        RECT r = item.rcItem;
        fill(dc, r, background);
        glyph(dc, ID_DEVICE, em, (r.top + r.bottom) / 2, em * 3 / 2, lilac);
        r.left += em * 5 / 2;
        wchar_t value[384]{};
        GetWindowTextW(item.hwndItem, value, 384);
        label(dc, value, r, muted);
    } else if (item.CtlID == ID_LIST) place(item);
    else if (item.CtlType == ODT_COMBOBOX) choice(item);
    else button(item, settings, studio, paused);
    if (item.CtlID != ID_LIST && (item.itemState & ODS_FOCUS) && !(item.itemState & ODS_NOFOCUSRECT)) {
        RECT r = item.rcItem;
        InflateRect(&r, -2, -2);
        DrawFocusRect(dc, &r);
    }
    RestoreDC(dc, saved);
}

void Appearance::slider(const NMCUSTOMDRAW& item) const {
    const auto dc = item.hdc;
    const auto slider = item.hdr.hwndFrom;
    RECT area{}, thumb{};
    GetClientRect(slider, &area);
    SendMessageW(slider, TBM_GETTHUMBRECT, 0, reinterpret_cast<LPARAM>(&thumb));
    const int saved = SaveDC(dc);
    fill(dc, area, background);
    if (item.hdr.idFrom == ID_LIST_SCROLL) {
        const int x = area.right / 2, a = std::max(2, em / 4);
        const ScrollThumb scroll(slider, area.bottom);
        tile(dc, {x-a, 0, x+a+1, area.bottom}, a, panel, panel);
        tile(dc, {x-a, scroll.top, x+a+1, scroll.top+scroll.length}, a,
             RGB(108, 104, 168), RGB(133, 129, 192));
        RestoreDC(dc, saved);
        return;
    }
    const int mid = area.bottom / 2, x = (thumb.left + thumb.right) / 2;
    const int a = std::max(4, em / 2), bar = std::max(2, em / 6);
    fill(dc, {area.left, mid - bar, area.right, mid + bar}, edge);
    tile(dc, {area.left, mid-bar, x+1, mid+bar+1}, bar, RGB(151, 116, 255), teal);
    tile(dc, {x-a-3, mid-a-3, x+a+4, mid+a+4}, a+3, RGB(23, 66, 82), RGB(23, 66, 82));
    tile(dc, {x-a, mid-a, x+a+1, mid+a+1}, a, teal, teal);
    if (GetFocus() == slider) DrawFocusRect(dc, &area);
    RestoreDC(dc, saved);
}
} // namespace mb
