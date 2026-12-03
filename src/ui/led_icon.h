// Runtime LED rendering.
// (C) 2026 Salvatore Meschini. MIT License.
#pragma once

#include "util/win.h"
#include "core/mode.h"
#include <cstdint>

namespace led {

// Renders a size x size LED into 'pixels' (top-down rows, BGRA, premultiplied alpha).
void Render(uint32_t* pixels, int size, Led color);

// Converts premultiplied BGRA pixels to straight alpha in place (the format icon resources use).
void Unpremultiply(uint32_t* pixels, int count);

// Creates an icon of the given size. Returns nullptr on failure.
HICON CreateIcon(Led color, int size);

// Creates a 32-bpp top-down premultiplied DIB section with the LED (for AlphaBlend).
HBITMAP CreateBitmap(Led color, int size);

}  // namespace led
