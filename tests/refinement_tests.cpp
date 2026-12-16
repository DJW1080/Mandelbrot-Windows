#include "model.hpp"
#include "refinement.hpp"

#include <cstdlib>
#include <iostream>

namespace {
void check(bool pass, const char* failure) {
    if (!pass) {
        std::cerr << failure << '\n';
        std::exit(EXIT_FAILURE);
    }
}

void checkMotion(int width, int height, double speed, mb::DetailBudget budget) {
    const auto start = mb::sample(mb::initialElapsed);
    const auto next = mb::sample(mb::initialElapsed + speed / 30);
    const int frames = mb::refinementFrames(start.span, next.span);
    const auto image = mb::fitImage(width, height, frames * budget.pixels);
    const int rows = budget.rows(image.width);
    const int draws = (image.height + rows - 1) / rows;
    const auto last = mb::sample(mb::initialElapsed + (2 * draws - 2) * speed / 30);
    check(start.span / last.span <= 1.35, "Image excessively enlarged before the next detail swap");
    check(image.width <= width && image.height <= height, "Unnecessary supersizing");
    check(image.width * height <= image.height * width &&
          image.height * width - image.width * height < width, "Incorrect coverage after rounding");
}
} // namespace

int main() {
    mb::DetailBudget budget;
    budget.observe(130000, 0);
    check(budget.pixels == 130000, "Unavailable timer changed the budget");
    for (double speed : {0.01, 1.0, 2.0}) {
        for (int width : {1920, 2560, 3840, 7680})
            checkMotion(width, width * 9 / 16, speed, budget);
        checkMotion(1080, 1920, speed, budget);
    }
    for (int i = 0; i < 8; ++i) budget.observe(budget.pixels, 1000000);
    check(budget.pixels == 4194304, "Fast GPU cannot use a larger budget");
    checkMotion(7680, 4320, 2.0, budget);
    check(mb::fitImage(7680, 4320, budget.pixels * 9).width == 7680,
          "Native resolution unavailable with sufficient throughput");
    budget.observe(100000, 1000000000);
    check(budget.pixels == 32768, "Expensive orbit work exceeded the budget floor");
    checkMotion(3840, 2160, 2.0, budget);
    check(budget.rows(65536) == 1, "A wide image must still make progress");
    check(mb::refinementFrames(1, 0.5) == 1, "Large camera jump requires a fresh view");
}
