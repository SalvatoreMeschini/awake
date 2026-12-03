// Runtime LED rendering: an anti-aliased disc with a radial gradient, a specular highlight and a thin dark outline.
// Every pixel is computed analytically, so the LED is crisp at any size and no image is shipped.
// (C) 2026 Salvatore Meschini. MIT License.
#include "ui/led_icon.h"

#include "util/handles.h"

namespace led {

namespace {

struct Rgb {
    float r, g, b;
};

struct Palette {
    Rgb light, base, dark;
};

Palette PaletteFor(Led c) {
    switch (c) {
    case Led::Green: return {{0.70f, 1.00f, 0.62f}, {0.16f, 0.78f, 0.27f}, {0.02f, 0.38f, 0.10f}};
    case Led::Amber: return {{1.00f, 0.93f, 0.55f}, {1.00f, 0.70f, 0.08f}, {0.66f, 0.33f, 0.00f}};
    case Led::Red: break;
    }
    return {{1.00f, 0.62f, 0.55f}, {0.90f, 0.17f, 0.15f}, {0.45f, 0.03f, 0.04f}};
}

float Clamp01(float v) { return v < 0.f ? 0.f : (v > 1.f ? 1.f : v); }

Rgb Lerp(Rgb a, Rgb b, float t) { return {a.r + (b.r - a.r) * t, a.g + (b.g - a.g) * t, a.b + (b.b - a.b) * t}; }

float Sqrt(float v) {
    // Newton iterations are plenty here and avoid pulling <cmath> into the build.
    if (v <= 0.f) return 0.f;
    float x = v > 1.f ? v : 1.f;
    for (int i = 0; i < 20; ++i) x = 0.5f * (x + v / x);
    return x;
}

uint8_t ToByte(float v) { return static_cast<uint8_t>(Clamp01(v) * 255.f + 0.5f); }

}  // namespace

void Render(uint32_t* pixels, int size, Led color) {
    if (!pixels || size <= 0) return;
    const Palette pal = PaletteFor(color);
    const float s = static_cast<float>(size);
    const float c = s * 0.5f;
    const float R = s * 0.47f;                         // outer radius, outline included
    const float ow = s / 16.f < 1.f ? 1.f : s / 16.f;  // outline width
    const float Ri = R - ow;                           // body radius
    const Rgb outline = Lerp(pal.dark, {0.08f, 0.08f, 0.08f}, 0.55f);
    // Gradient centre is up and to the left, like a light source above the LED.
    const float gx = c - 0.22f * Ri, gy = c - 0.28f * Ri;
    // Specular highlight: a soft ellipse in the upper part of the body.
    const float hx = c, hy = c - 0.45f * Ri, hrx = 0.58f * Ri, hry = 0.36f * Ri;

    for (int y = 0; y < size; ++y) {
        for (int x = 0; x < size; ++x) {
            const float px = static_cast<float>(x) + 0.5f, py = static_cast<float>(y) + 0.5f;
            const float dx = px - c, dy = py - c;
            const float d = Sqrt(dx * dx + dy * dy);
            const float aOuter = Clamp01(R - d + 0.5f);
            if (aOuter <= 0.f) {
                pixels[y * size + x] = 0;
                continue;
            }
            const float aInner = Clamp01(Ri - d + 0.5f);

            // Body: light -> base -> dark along the distance from the gradient centre.
            const float gdx = px - gx, gdy = py - gy;
            const float t = Clamp01(Sqrt(gdx * gdx + gdy * gdy) / (Ri * 1.55f));
            Rgb body = t < 0.45f ? Lerp(pal.light, pal.base, t / 0.45f) : Lerp(pal.base, pal.dark, (t - 0.45f) / 0.55f);

            // Highlight.
            const float ex = (px - hx) / hrx, ey = (py - hy) / hry;
            const float e = ex * ex + ey * ey;
            if (e < 1.f) {
                const float k = (1.f - e) * (1.f - e) * 0.85f;
                body = Lerp(body, {1.f, 1.f, 1.f}, k);
            }

            const Rgb col = Lerp(outline, body, aInner);
            const float a = aOuter;
            const uint32_t A = ToByte(a), Rr = ToByte(col.r * a), G = ToByte(col.g * a), B = ToByte(col.b * a);
            pixels[y * size + x] = (A << 24) | (Rr << 16) | (G << 8) | B;
        }
    }
}

void Unpremultiply(uint32_t* pixels, int count) {
    for (int i = 0; i < count; ++i) {
        const uint32_t p = pixels[i];
        const uint32_t a = p >> 24;
        if (a == 0 || a == 255) continue;
        uint32_t r = ((p >> 16) & 0xFF) * 255 / a, g = ((p >> 8) & 0xFF) * 255 / a, b = (p & 0xFF) * 255 / a;
        if (r > 255) r = 255;
        if (g > 255) g = 255;
        if (b > 255) b = 255;
        pixels[i] = (a << 24) | (r << 16) | (g << 8) | b;
    }
}

namespace {

HBITMAP CreateDib(int size, uint32_t** bits) {
    BITMAPINFO bmi{};
    bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bmi.bmiHeader.biWidth = size;
    bmi.bmiHeader.biHeight = -size;  // top-down
    bmi.bmiHeader.biPlanes = 1;
    bmi.bmiHeader.biBitCount = 32;
    bmi.bmiHeader.biCompression = BI_RGB;
    void* p = nullptr;
    HBITMAP bmp = ::CreateDIBSection(nullptr, &bmi, DIB_RGB_COLORS, &p, nullptr, 0);
    *bits = static_cast<uint32_t*>(p);
    return bmp;
}

}  // namespace

HBITMAP CreateBitmap(Led color, int size) {
    if (size <= 0 || size > 1024) return nullptr;
    uint32_t* bits = nullptr;
    HBITMAP bmp = CreateDib(size, &bits);
    if (!bmp || !bits) {
        if (bmp) ::DeleteObject(bmp);
        return nullptr;
    }
    Render(bits, size, color);
    ::GdiFlush();
    return bmp;
}

HICON CreateIcon(Led color, int size) {
    if (size <= 0 || size > 1024) return nullptr;
    uint32_t* bits = nullptr;
    UniqueBitmap colorBmp(CreateDib(size, &bits));
    if (!colorBmp || !bits) return nullptr;
    Render(bits, size, color);
    // Icon bitmaps carry straight (non-premultiplied) alpha; Windows premultiplies when it draws them.
    Unpremultiply(bits, size * size);
    ::GdiFlush();
    UniqueBitmap mask(::CreateBitmap(size, size, 1, 1, nullptr));
    if (!mask) return nullptr;
    {
        // An all-zero AND mask: the alpha channel decides transparency.
        HDC dc = ::CreateCompatibleDC(nullptr);
        if (dc) {
            HGDIOBJ old = ::SelectObject(dc, mask.Get());
            ::PatBlt(dc, 0, 0, size, size, BLACKNESS);
            ::SelectObject(dc, old);
            ::DeleteDC(dc);
        }
    }
    ICONINFO ii{};
    ii.fIcon = TRUE;
    ii.hbmColor = colorBmp.Get();
    ii.hbmMask = mask.Get();
    return ::CreateIconIndirect(&ii);
}

}  // namespace led
