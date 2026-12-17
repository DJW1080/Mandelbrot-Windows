#pragma once

#include "saver.hpp"
#include <commctrl.h>
#include <array>

namespace mb {

std::wstring zoomText(double magnification);

// The artwork, control colours and fonts belong to Settings only. The
// preview and the thumbnails still use the screen saver's own renderer.
class Appearance {
public:
    static constexpr COLORREF background = RGB(13, 15, 35);
    static constexpr COLORREF text = RGB(241, 243, 255);
    static constexpr COLORREF muted = RGB(168, 177, 209);
    static constexpr COLORREF teal = RGB(89, 242, 213);
    static constexpr COLORREF lilac = RGB(185, 166, 255);
    static constexpr COLORREF edge = RGB(51, 56, 91);
    static constexpr COLORREF panel = RGB(26, 30, 58);
    static constexpr COLORREF active = RGB(46, 44, 88);

    HBRUSH brush = CreateSolidBrush(background);
    Appearance();
    Appearance(const Appearance&) = delete;
    Appearance& operator=(const Appearance&) = delete;
    ~Appearance();
    void scale(HWND window);
    void loadThumbnail(Canvas& canvas, int index);
    bool hasThumbnail(int index) const { return !thumbnails[index].empty(); }
    void draw(const DRAWITEMSTRUCT& item, const Settings& settings, bool studio, bool paused) const;
    void slider(const NMCUSTOMDRAW& item) const;
private:
    ULONG_PTR token = 0;
    HFONT heading = nullptr, title = nullptr, bold = nullptr, small = nullptr, regular = nullptr, exponent = nullptr;
    int em = 12;
    static constexpr int width = 160, height = 90;
    std::array<std::vector<unsigned char>, regions.size()> thumbnails;
    void header(const DRAWITEMSTRUCT& item) const;
    void zoomLabel(HDC dc, const std::wstring& caption, RECT r, COLORREF ink) const;
    void place(const DRAWITEMSTRUCT& item) const;
    void button(const DRAWITEMSTRUCT& item, const Settings& settings, bool studio, bool paused) const;
};

} // namespace mb
