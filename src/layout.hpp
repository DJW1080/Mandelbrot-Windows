#pragma once

#include "resource.h"

#include <algorithm>

namespace mb {

// Positions in dialog units. Keep the controls and their labels at the
// system font size. Shrink the preview and the gaps between complete rows.
struct DialogLayout {
    static constexpr int minWidth = 426;
    static constexpr int minHeight = 230;

    int dx, dy;

    constexpr DialogLayout(int width, int height)
        : dx(DIALOG_WIDTH - std::clamp(width, minWidth, DIALOG_WIDTH)),
          dy(DIALOG_HEIGHT - std::clamp(height, minHeight, DIALOG_HEIGHT)) {}

    // Interpolate to a compact layout with space for both lines of the
    // quality description, the slider captions and both rows of buttons.
    constexpr int shift(int compact) const {
        return dy * compact / (DIALOG_HEIGHT - minHeight);
    }

    template<class Rect>
    constexpr Rect place(int id, Rect r) const {
        if (r.left >= 350 || id == ID_FULL || id == ID_REGION_NUMBER) {
            r.left -= dx;
            r.right -= dx;
        } else if (id != ID_PAUSE && id != ID_NEXT) {
            r.right -= dx;
        }

        int offset = 0;
        switch (id) {
        case ID_REGION: case ID_REGION_NUMBER: case ID_HEADING:
            offset = shift(5);
            break;
        case ID_CANVAS: case ID_FAILURE:
            r.top -= shift(9);
            r.bottom -= shift(47);
            return r;
        case ID_PALETTE_LABEL: case ID_PALETTE:
            offset = shift(9);
            break;
        case ID_QUALITY_LABEL: case ID_QUALITY: case ID_QUALITY_INFO:
            offset = shift(20);
            break;
        case ID_SPEED_LABEL: case ID_RATE: case ID_SPEED: case ID_SLOW: case ID_FAST:
            offset = shift(27);
            break;
        case ID_PAUSE: case ID_NEXT: case ID_FULL: case ID_DEFAULTS:
            offset = shift(47);
            break;
        case ID_DIVIDER:
            offset = shift(52);
            break;
        default: // Device status, Save, Cancel
            offset = shift(54);
        }
        r.top -= offset;
        r.bottom -= offset;
        return r;
    }
};
} // namespace mb
