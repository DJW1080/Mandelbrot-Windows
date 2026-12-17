#pragma once

#include "resource.h"
#include <algorithm>

namespace mb {

// Keep control sizes in dialog units. Compress margins and group spacing
// before asking Windows for scrollbars on a small work area.
struct DialogLayout {
    static constexpr int minWidth = 526;
    static constexpr int minHeight = 310;

    int dx, dy;

    constexpr DialogLayout(int width, int height)
        : dx(DIALOG_WIDTH - std::clamp(width, minWidth, DIALOG_WIDTH)),
          dy(DIALOG_HEIGHT - std::clamp(height, minHeight, DIALOG_HEIGHT)) {}

    constexpr int shift(int compact) const {
        return dy * compact / (DIALOG_HEIGHT - minHeight);
    }

    template<class Rect>
    constexpr Rect place(int id, Rect r) const {
        switch (id) {
        case ID_HEADING: case ID_CANVAS: case ID_FAILURE: case ID_TIMELINE:
        case ID_REGION: case ID_REGION_NUMBER: case ID_DEVICE: case ID_DIVIDER:
            break; // These stretch across the available width.
        default:
            r.left -= dx;
        }
        r.right -= dx;

        const int header = shift(20);
        const int transport = dy - shift(12);
        int offset = 0;
        switch (id) {
        case ID_HEADING:
            r.bottom -= header;
            return r;
        case ID_FULL: case ID_IMAGE:
            offset = header / 2;
            break;
        case ID_PLACES: case ID_STUDIO: case ID_START: case ID_REPEAT:
            offset = header;
            break;
        case ID_CANVAS: case ID_FAILURE: case ID_LIST: case ID_LIST_SCROLL:
            r.top -= header;
            r.bottom -= transport;
            return r;
        case ID_PALETTE_LABEL: case ID_PALETTE: case ID_CYCLE:
            offset = header + shift(12);
            break;
        case ID_QUALITY_LABEL: case ID_QUALITY: case ID_QUALITY_INFO:
            offset = header + shift(23);
            break;
        case ID_SPEED_LABEL: case ID_RATE: case ID_SPEED: case ID_SLOW: case ID_FAST:
            offset = header + shift(31);
            break;
        case ID_DIVIDER:
            offset = dy - shift(5);
            break;
        case ID_DEVICE: case ID_DEFAULTS: case 1: case 2: // IDOK and IDCANCEL
            offset = dy - shift(2);
            break;
        default:
            offset = transport;
        }
        r.top -= offset;
        r.bottom -= offset;
        return r;
    }
};
} // namespace mb
