#include "layout.hpp"

#include <cstdlib>
#include <iostream>

namespace {
struct Rect { int left, top, right, bottom; };
struct Control { int id; Rect rect; };

// Resource coordinates, with a conservative height for closed combo boxes.
constexpr Control controls[]{
    {ID_REGION, {14, 11, 248, 28}}, {ID_REGION_NUMBER, {250, 11, 340, 28}},
    {ID_CANVAS, {14, 35, 340, 215}}, {ID_HEADING, {358, 11, 512, 28}},
    {ID_PALETTE_LABEL, {358, 35, 512, 47}}, {ID_PALETTE, {358, 49, 512, 68}},
    {ID_QUALITY_LABEL, {358, 82, 512, 94}}, {ID_QUALITY, {358, 96, 512, 115}},
    {ID_QUALITY_INFO, {358, 116, 512, 140}}, {ID_SPEED_LABEL, {358, 151, 458, 163}},
    {ID_RATE, {458, 151, 512, 163}}, {ID_SPEED, {354, 166, 516, 185}},
    {ID_SLOW, {358, 186, 433, 198}}, {ID_FAST, {437, 186, 512, 198}},
    {ID_PAUSE, {14, 223, 71, 241}}, {ID_NEXT, {77, 223, 149, 241}},
    {ID_FULL, {263, 223, 340, 241}}, {ID_DEFAULTS, {416, 223, 512, 241}},
    {ID_DIVIDER, {0, 251, 526, 252}}, {ID_DEVICE, {14, 260, 347, 278}},
    {1, {364, 260, 435, 278}}, {2, {441, 260, 512, 278}}
};

bool fits(const mb::DialogLayout& layout) {
    const auto error = layout.place(ID_FAILURE, Rect{24, 60, 330, 180});
    for (auto item : controls) {
        const auto a = layout.place(item.id, item.rect);
        if (a.left < 0 || a.top < 0 || a.right > DIALOG_WIDTH - layout.dx ||
            a.bottom > DIALOG_HEIGHT - layout.dy || a.left >= a.right || a.top >= a.bottom)
            return false;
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
