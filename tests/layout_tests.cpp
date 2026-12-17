#include "layout.hpp"

#include <cstdlib>
#include <iostream>

namespace {
struct Rect { int left, top, right, bottom; };
struct Control { int id; Rect rect; };

// Resource coordinates, with a conservative height for closed combo boxes.
constexpr Control controls[]{
    {ID_HEADING, {0, 0, 486, 52}},
    {ID_IMAGE, {490, 15, 572, 37}},
    {ID_FULL, {579, 15, 662, 37}},
    {ID_CANVAS, {14, 52, 436, 289}},
    {ID_TIMELINE, {14, 293, 436, 305}},
    {ID_REGION, {14, 309, 312, 327}},
    {ID_REGION_NUMBER, {14, 329, 312, 342}},
    {ID_PREVIOUS, {326, 314, 354, 339}},
    {ID_PAUSE, {361, 309, 401, 343}},
    {ID_NEXT, {408, 314, 436, 339}},
    {ID_PLACES, {450, 52, 559, 76}},
    {ID_STUDIO, {559, 52, 662, 76}},
    {ID_START, {452, 82, 660, 96}},
    {ID_REPEAT, {452, 99, 660, 119}},
    {ID_PALETTE_LABEL, {452, 134, 660, 146}},
    {ID_PALETTE, {452, 148, 660, 168}},
    {ID_CYCLE, {452, 170, 660, 188}},
    {ID_QUALITY_LABEL, {452, 201, 660, 213}},
    {ID_QUALITY, {452, 215, 660, 235}},
    {ID_QUALITY_INFO, {452, 238, 660, 250}},
    {ID_SPEED_LABEL, {452, 260, 598, 272}},
    {ID_RATE, {598, 260, 660, 272}},
    {ID_SPEED, {452, 274, 660, 290}},
    {ID_SLOW, {452, 291, 548, 301}},
    {ID_FAST, {564, 291, 660, 301}},
    {ID_COPY, {452, 322, 660, 343}},
    {ID_DIVIDER, {0, 354, 676, 355}},
    {ID_DEVICE, {14, 362, 418, 384}},
    {ID_DEFAULTS, {424, 362, 492, 384}},
    {2, {502, 362, 562, 384}},
    {1, {570, 362, 662, 384}},
};

bool fits(const mb::DialogLayout& layout) {
    const auto error = layout.place(ID_FAILURE, Rect{24, 64, 426, 274});
    const auto list = layout.place(ID_LIST, Rect{450, 82, 652, 343});
    const auto scroll = layout.place(ID_LIST_SCROLL, Rect{653, 82, 662, 343});
    if (list.right >= scroll.left || list.top != scroll.top || list.bottom != scroll.bottom ||
        scroll.right > DIALOG_WIDTH - layout.dx) return false;
    for (auto item : controls) {
        const auto a = layout.place(item.id, item.rect);
        if (a.left < 0 || a.top < 0 || a.right > DIALOG_WIDTH - layout.dx ||
            a.bottom > DIALOG_HEIGHT - layout.dy || a.left >= a.right || a.top >= a.bottom)
            return false;
        if (item.id == ID_CANVAS && (a.right >= list.left || a.top + 30 != list.top ||
            list.right > DIALOG_WIDTH - layout.dx || list.bottom != 343 - layout.dy + layout.shift(12))) return false;
        if (item.id == ID_CANVAS && (error.left < a.left || error.top < a.top ||
            error.right > a.right || error.bottom > a.bottom || error.top >= error.bottom))
            return false;
        for (auto other : controls) {
            if (item.id == other.id) break;
            const auto b = layout.place(other.id, other.rect);
            if (a.left < b.right && b.left < a.right && a.top < b.bottom && b.top < a.bottom)
                return false;
        }
    }
    return true;
}
} // namespace

int main() {
    for (int width = mb::DialogLayout::minWidth - 1; width <= DIALOG_WIDTH; ++width) {
        for (int height = mb::DialogLayout::minHeight - 1; height <= DIALOG_HEIGHT; ++height) {
            if (!fits({width, height})) {
                std::cerr << "Controls overlap or fall outside " << width << " x " << height << '\n';
                return EXIT_FAILURE;
            }
        }
    }
}
