#pragma once

#include <windows.h>

#include <vector>

namespace mb {

// Save a bottom-up RGBA8 snapshot from OpenGL. Cancelling leaves it unsaved.
void saveImage(HWND owner, int width, int height, const std::vector<unsigned char>& rgba);

} // namespace mb
