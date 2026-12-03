// Custom-painted controls.
// (C) 2026 Salvatore Meschini. MIT License.
#include "ui/controls.h"

#include "core/i18n.h"
#include "ui/layout.h"
#include "ui/theme.h"

#include "util/comptr.h"

#include <commctrl.h>
#include <oleacc.h>

namespace ui {

namespace {

float Clamp01(float v) { return v < 0.f ? 0.f : (v > 1.f ? 1.f : v); }

float Length(float x, float y) {
    float v = x * x + y * y;
    if (v <= 0.f) return 0.f;
    float r = v > 1.f ? v : 1.f;
    for (int i = 0; i < 12; ++i) r = 0.5f * (r + v / r);
    return r;
}

uint32_t Mix(uint32_t dst, COLORREF c, float a) {
    const auto ch = [a](uint32_t d, uint32_t s) {
        return static_cast<uint32_t>(static_cast<float>(d) + (static_cast<float>(s) - static_cast<float>(d)) * a +
                                     0.5f);
    };
    const uint32_t r = ch((dst >> 16) & 0xFF, GetRValue(c));
    const uint32_t g = ch((dst >> 8) & 0xFF, GetGValue(c));
    const uint32_t b = ch(dst & 0xFF, GetBValue(c));
    return 0xFF000000u | (r << 16) | (g << 8) | b;
}

bool KeyboardCues(HWND h) { return !(::SendMessageW(h, WM_QUERYUISTATE, 0, 0) & UISF_HIDEFOCUS); }

bool IsRtl(HWND h) { return (::GetWindowLongPtrW(h, GWL_EXSTYLE) & WS_EX_LAYOUTRTL) != 0; }

// The parts of a custom control, in client coordinates (logical; mirrored automatically in RTL windows).
struct ToggleGeom {
    RECT text;
    RECT track;
};

ToggleGeom ToggleLayout(const RECT& rc, UINT dpi) {
    ToggleGeom g{};
    const int tw = Scale(40, dpi), th = Scale(20, dpi);
    const int focusPad = Scale(3, dpi);
    g.track.right = rc.right - focusPad;
    g.track.left = g.track.right - tw;
    g.track.top = (rc.top + rc.bottom - th) / 2;
    g.track.bottom = g.track.top + th;
    g.text = rc;
    g.text.right = g.track.left - Scale(12, dpi);
    return g;
}

void PaintToggle(HWND h, HDC dc, const RECT& rc, UINT dpi) {
    const theme::Palette& p = theme::Colors();
    const bool on = ::SendMessageW(h, BM_GETCHECK, 0, 0) == BST_CHECKED;
    const LRESULT state = ::SendMessageW(h, BM_GETSTATE, 0, 0);
    const bool hot = (state & BST_HOT) != 0, pressed = (state & BST_PUSHED) != 0;
    const bool enabled = ::IsWindowEnabled(h) != FALSE;
    const bool focus = ::GetFocus() == h && KeyboardCues(h);

    ::FillRect(dc, &rc, theme::CardBrush());
    ToggleGeom g = ToggleLayout(rc, dpi);

    // "On"/"Off" label.
    HFONT font = reinterpret_cast<HFONT>(::SendMessageW(h, WM_GETFONT, 0, 0));
    SelectObjectScope sel(dc, font);
    ::SetBkMode(dc, TRANSPARENT);
    ::SetTextColor(dc, enabled ? p.text : p.disabled);
    UINT fmt = DT_SINGLELINE | DT_VCENTER | DT_RIGHT | DT_NOPREFIX;
    if (IsRtl(h)) fmt |= DT_RTLREADING;
    ::DrawTextW(dc, i18n::Tr(on ? S::ToggleOn : S::ToggleOff), -1, &g.text, fmt);

    // Switch.
    const int pad = Scale(3, dpi);
    const int w = g.track.right - g.track.left + 2 * pad, hh = g.track.bottom - g.track.top + 2 * pad;
    AaCanvas c;
    if (!c.Begin(w, hh, p.card)) return;
    const float x = static_cast<float>(pad), y = static_cast<float>(pad);
    const float tw = static_cast<float>(g.track.right - g.track.left),
                th = static_cast<float>(g.track.bottom - g.track.top);
    const float r = th / 2.f;
    const float stroke = static_cast<float>(Scale(1, dpi));
    COLORREF accent = enabled ? p.accent : p.disabled;
    if (on) {
        c.FillRoundRect(x, y, tw, th, r, hot && !p.highContrast ? theme::Blend(accent, p.card, 12) : accent);
    } else {
        c.FillRoundRect(x, y, tw, th, r, hot ? p.controlHover : p.card);
        c.StrokeRoundRect(x, y, tw, th, r, stroke, enabled ? p.controlStroke : p.disabled);
    }
    float knob = th * (hot ? 0.35f : 0.30f);
    if (pressed) knob = th * 0.36f;
    const float cy = y + th / 2.f;
    const float cx = on ? x + tw - r : x + r;
    COLORREF knobColor = on ? (enabled ? p.accentText : p.card) : (enabled ? p.controlStroke : p.disabled);
    c.FillCircle(cx, cy, knob, knobColor);
    if (focus) {
        const float fp = static_cast<float>(pad) - stroke * 1.5f;
        c.StrokeRoundRect(x - fp, y - fp, tw + 2 * fp, th + 2 * fp, r + fp, stroke * 1.5f, p.focus);
    }
    c.Blit(dc, g.track.left - pad, g.track.top - pad);
}

void PaintRadio(HWND h, HDC dc, const RECT& rc, UINT dpi) {
    const theme::Palette& p = theme::Colors();
    const bool on = ::SendMessageW(h, BM_GETCHECK, 0, 0) == BST_CHECKED;
    const LRESULT state = ::SendMessageW(h, BM_GETSTATE, 0, 0);
    const bool hot = (state & BST_HOT) != 0;
    const bool enabled = ::IsWindowEnabled(h) != FALSE;
    const bool focus = ::GetFocus() == h && KeyboardCues(h);

    ::FillRect(dc, &rc, theme::CardBrush());
    HFONT font = reinterpret_cast<HFONT>(::SendMessageW(h, WM_GETFONT, 0, 0));
    SelectObjectScope sel(dc, font);
    TEXTMETRICW tm{};
    ::GetTextMetricsW(dc, &tm);

    const int d = Scale(20, dpi), pad = Scale(2, dpi);
    // Align the circle with the first line of text.
    const int lineTop = rc.top + Scale(4, dpi);
    const int cyPx = lineTop + tm.tmHeight / 2;
    AaCanvas c;
    if (c.Begin(d + 2 * pad, d + 2 * pad, p.card)) {
        const float r = static_cast<float>(d) / 2.f, o = static_cast<float>(pad);
        const float stroke = static_cast<float>(Scale(1, dpi));
        COLORREF accent = enabled ? p.accent : p.disabled;
        if (on) {
            c.FillCircle(o + r, o + r, r, accent);
            c.FillCircle(o + r, o + r, r * (hot ? 0.45f : 0.38f), enabled ? p.accentText : p.card);
        } else {
            c.FillCircle(o + r, o + r, r, hot ? p.controlHover : p.card);
            c.StrokeRoundRect(o, o, 2 * r, 2 * r, r, stroke, enabled ? p.controlStroke : p.disabled);
        }
        c.Blit(dc, rc.left, cyPx - d / 2 - pad);
    }

    RECT text = rc;
    text.left = rc.left + d + 2 * pad + Scale(8, dpi);
    text.top = lineTop;
    wchar_t buf[512];
    ::GetWindowTextW(h, buf, 512);
    ::SetBkMode(dc, TRANSPARENT);
    ::SetTextColor(dc, enabled ? p.text : p.disabled);
    UINT fmt = DT_WORDBREAK | (KeyboardCues(h) ? 0u : static_cast<UINT>(DT_HIDEPREFIX));
    if (IsRtl(h)) fmt |= DT_RTLREADING;
    RECT measured = text;
    ::DrawTextW(dc, buf, -1, &measured, fmt | DT_CALCRECT);
    ::DrawTextW(dc, buf, -1, &text, fmt);
    if (focus) {
        RECT fr = measured;
        ::InflateRect(&fr, Scale(3, dpi), Scale(1, dpi));
        ::SetTextColor(dc, p.focus);
        ::SetBkColor(dc, p.card);
        ::DrawFocusRect(dc, &fr);
    }
}

void PaintLink(HWND h, HDC dc, const RECT& rc, UINT dpi) {
    const theme::Palette& p = theme::Colors();
    const LRESULT state = ::SendMessageW(h, BM_GETSTATE, 0, 0);
    const bool hot = (state & BST_HOT) != 0;
    const bool enabled = ::IsWindowEnabled(h) != FALSE;
    const bool focus = ::GetFocus() == h && KeyboardCues(h);
    ::FillRect(dc, &rc, theme::CardBrush());

    HFONT font = reinterpret_cast<HFONT>(::SendMessageW(h, WM_GETFONT, 0, 0));
    UniqueFont underline;
    if (hot) {
        LOGFONTW lf{};
        ::GetObjectW(font, sizeof(lf), &lf);
        lf.lfUnderline = TRUE;
        underline.Reset(::CreateFontIndirectW(&lf));
    }
    SelectObjectScope sel(dc, underline ? underline.Get() : font);
    wchar_t buf[256];
    ::GetWindowTextW(h, buf, 256);
    ::SetBkMode(dc, TRANSPARENT);
    ::SetTextColor(dc, enabled ? p.link : p.disabled);
    RECT text = rc;
    ::InflateRect(&text, -Scale(4, dpi), 0);
    UINT fmt = DT_SINGLELINE | DT_VCENTER | (KeyboardCues(h) ? 0u : static_cast<UINT>(DT_HIDEPREFIX));
    if (IsRtl(h)) fmt |= DT_RTLREADING;
    ::DrawTextW(dc, buf, -1, &text, fmt);
    if (focus) {
        RECT fr = rc;
        ::SetTextColor(dc, p.focus);
        ::SetBkColor(dc, p.card);
        ::DrawFocusRect(dc, &fr);
    }
}

// Per-control data, owned by the subclass and freed with the window.
struct CustomData {
    CustomKind kind;
    wchar_t glyph;
    HFONT iconFont;
};

void DrawGlyph(HDC dc, const CustomData& d, const RECT& r, COLORREF color) {
    if (!d.glyph || !d.iconFont) return;
    SelectObjectScope sel(dc, d.iconFont);
    ::SetBkMode(dc, TRANSPARENT);
    ::SetTextColor(dc, color);
    RECT rr = r;
    ::DrawTextW(dc, &d.glyph, 1, &rr, DT_SINGLELINE | DT_CENTER | DT_VCENTER | DT_NOPREFIX);
}

void PaintNav(HWND h, HDC dc, const RECT& rc, UINT dpi, const CustomData& d) {
    const theme::Palette& p = theme::Colors();
    const bool selected = ::SendMessageW(h, BM_GETCHECK, 0, 0) == BST_CHECKED;
    const bool hot = (::SendMessageW(h, BM_GETSTATE, 0, 0) & BST_HOT) != 0;
    const bool focus = ::GetFocus() == h && KeyboardCues(h);
    const int w = rc.right - rc.left, hh = rc.bottom - rc.top;
    AaCanvas c;
    if (c.Begin(w, hh, p.window)) {
        const float inset = static_cast<float>(Scale(2, dpi));
        const float r = static_cast<float>(Scale(5, dpi));
        if (selected || hot)
            c.FillRoundRect(inset, inset, static_cast<float>(w) - 2 * inset, static_cast<float>(hh) - 2 * inset, r,
                            selected ? p.subtleSelected : p.subtle);
        if (selected) {
            const float pw = static_cast<float>(Scale(3, dpi)), ph = static_cast<float>(Scale(16, dpi));
            c.FillRoundRect(inset, (static_cast<float>(hh) - ph) / 2.f, pw, ph, pw / 2.f, p.accent);
        }
        if (focus) {
            // A solid rounded outline (an XOR focus rectangle would recolour the accent pill).
            const float sw = static_cast<float>(Scale(2, dpi));
            c.StrokeRoundRect(inset, inset, static_cast<float>(w) - 2 * inset, static_cast<float>(hh) - 2 * inset, r,
                              sw, p.focus);
        }
        c.Blit(dc, rc.left, rc.top);
    } else {
        ::FillRect(dc, &rc, theme::WindowBrush());
    }
    const COLORREF text = (selected && p.highContrast) ? p.accentText : p.text;
    RECT glyph = rc;
    glyph.left = rc.left + Scale(12, dpi);
    glyph.right = glyph.left + Scale(24, dpi);
    DrawGlyph(dc, d, glyph, text);

    HFONT font = reinterpret_cast<HFONT>(::SendMessageW(h, WM_GETFONT, 0, 0));
    SelectObjectScope sel(dc, font);
    wchar_t buf[128];
    ::GetWindowTextW(h, buf, 128);
    RECT tr = rc;
    tr.left = glyph.right + Scale(12, dpi);
    tr.right -= Scale(8, dpi);
    ::SetBkMode(dc, TRANSPARENT);
    ::SetTextColor(dc, text);
    UINT fmt = DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS | DT_NOPREFIX;
    if (IsRtl(h)) fmt |= DT_RTLREADING;
    ::DrawTextW(dc, buf, -1, &tr, fmt);
}

void PaintIcon(HWND h, HDC dc, const RECT& rc, UINT dpi, const CustomData& d) {
    const theme::Palette& p = theme::Colors();
    const LRESULT state = ::SendMessageW(h, BM_GETSTATE, 0, 0);
    const bool hot = (state & BST_HOT) != 0, pressed = (state & BST_PUSHED) != 0;
    const bool enabled = ::IsWindowEnabled(h) != FALSE;
    const bool focus = ::GetFocus() == h && KeyboardCues(h);
    const int w = rc.right - rc.left, hh = rc.bottom - rc.top;
    AaCanvas c;
    if (c.Begin(w, hh, p.card)) {
        if (enabled && (hot || pressed)) {
            const float r = static_cast<float>(Scale(4, dpi));
            c.FillRoundRect(0, 0, static_cast<float>(w), static_cast<float>(hh), r,
                            pressed ? p.subtleSelected : p.subtle);
        }
        c.Blit(dc, rc.left, rc.top);
    } else {
        ::FillRect(dc, &rc, theme::CardBrush());
    }
    DrawGlyph(dc, d, rc, enabled ? p.text : p.disabled);
    if (focus) {
        RECT fr = rc;
        ::InflateRect(&fr, -Scale(1, dpi), -Scale(1, dpi));
        ::SetTextColor(dc, p.focus);
        ::SetBkColor(dc, p.card);
        ::DrawFocusRect(dc, &fr);
    }
}

void Paint(HWND h, HDC dc, const CustomData& d) {
    RECT rc;
    ::GetClientRect(h, &rc);
    const UINT dpi = ::GetDpiForWindow(h);
    switch (d.kind) {
    case CustomKind::Toggle: PaintToggle(h, dc, rc, dpi); break;
    case CustomKind::Radio: PaintRadio(h, dc, rc, dpi); break;
    case CustomKind::Link: PaintLink(h, dc, rc, dpi); break;
    case CustomKind::Nav: PaintNav(h, dc, rc, dpi, d); break;
    case CustomKind::Icon: PaintIcon(h, dc, rc, dpi, d); break;
    }
}

LRESULT CALLBACK CustomProc(HWND h, UINT msg, WPARAM wp, LPARAM lp, UINT_PTR id, DWORD_PTR ref) {
    auto* data = reinterpret_cast<CustomData*>(ref);
    switch (msg) {
    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC dc = ::BeginPaint(h, &ps);
        if (dc) Paint(h, dc, *data);
        ::EndPaint(h, &ps);
        return 0;
    }
    case WM_PRINTCLIENT: Paint(h, reinterpret_cast<HDC>(wp), *data); return 0;
    case WM_ERASEBKGND: return 1;
    case WM_NCDESTROY:
        ::RemoveWindowSubclass(h, &CustomProc, id);
        delete data;
        break;
    case WM_SETFOCUS:
    case WM_KILLFOCUS:
    case WM_ENABLE:
    case WM_SETTEXT:
    case BM_SETCHECK:
    case BM_SETSTATE:
    case WM_LBUTTONDOWN:
    case WM_LBUTTONUP:
    case WM_LBUTTONDBLCLK:
    case WM_KEYDOWN:
    case WM_KEYUP:
    case WM_CHAR:
    case WM_MOUSEMOVE:
    case WM_MOUSELEAVE:
    case WM_CAPTURECHANGED:
    case WM_UPDATEUISTATE:
    case WM_CANCELMODE: {
        // The button control draws itself directly (outside WM_PAINT) when its state changes. Suspend
        // redrawing around the default handling, then repaint with our own look.
        if (!::IsWindowVisible(h)) return ::DefSubclassProc(h, msg, wp, lp);
        ::DefWindowProcW(h, WM_SETREDRAW, FALSE, 0);
        LRESULT r = ::DefSubclassProc(h, msg, wp, lp);
        if (::IsWindow(h)) {
            ::DefWindowProcW(h, WM_SETREDRAW, TRUE, 0);
            ::InvalidateRect(h, nullptr, FALSE);
            // The button raised its own state-change event while it reported itself invisible; repeat it now so
            // that screen readers announce "checked"/"unchecked".
            if (msg == BM_SETCHECK || msg == WM_LBUTTONUP || msg == WM_KEYUP)
                ::NotifyWinEvent(EVENT_OBJECT_STATECHANGE, h, OBJID_CLIENT, CHILDID_SELF);
        }
        return r;
    }
    default: break;
    }
    return ::DefSubclassProc(h, msg, wp, lp);
}

}  // namespace

AaCanvas::~AaCanvas() {
    if (dc_) {
        ::SelectObject(dc_, old_);
        ::DeleteDC(dc_);
    }
}

bool AaCanvas::Begin(int width, int height, COLORREF bg) {
    if (width <= 0 || height <= 0) return false;
    BITMAPINFO bmi{};
    bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bmi.bmiHeader.biWidth = width;
    bmi.bmiHeader.biHeight = -height;
    bmi.bmiHeader.biPlanes = 1;
    bmi.bmiHeader.biBitCount = 32;
    bmi.bmiHeader.biCompression = BI_RGB;
    void* bits = nullptr;
    bmp_.Reset(::CreateDIBSection(nullptr, &bmi, DIB_RGB_COLORS, &bits, nullptr, 0));
    if (!bmp_ || !bits) return false;
    dc_ = ::CreateCompatibleDC(nullptr);
    if (!dc_) return false;
    old_ = ::SelectObject(dc_, bmp_.Get());
    bits_ = static_cast<uint32_t*>(bits);
    w_ = width;
    h_ = height;
    const uint32_t px = 0xFF000000u | (static_cast<uint32_t>(GetRValue(bg)) << 16) |
                        (static_cast<uint32_t>(GetGValue(bg)) << 8) | GetBValue(bg);
    for (int i = 0; i < w_ * h_; ++i) bits_[i] = px;
    return true;
}

void AaCanvas::Shape(float x, float y, float w, float h, float radius, float strokeWidth, COLORREF color) {
    if (!bits_ || w <= 0.f || h <= 0.f) return;
    const float hw = w / 2.f, hh = h / 2.f;
    const float cx = x + hw, cy = y + hh;
    if (radius > hw) radius = hw;
    if (radius > hh) radius = hh;
    int x0 = static_cast<int>(x) - 1, y0 = static_cast<int>(y) - 1;
    int x1 = static_cast<int>(x + w) + 2, y1 = static_cast<int>(y + h) + 2;
    if (x0 < 0) x0 = 0;
    if (y0 < 0) y0 = 0;
    if (x1 > w_) x1 = w_;
    if (y1 > h_) y1 = h_;
    for (int py = y0; py < y1; ++py) {
        for (int px = x0; px < x1; ++px) {
            float qx = (static_cast<float>(px) + 0.5f - cx), qy = (static_cast<float>(py) + 0.5f - cy);
            qx = (qx < 0 ? -qx : qx) - (hw - radius);
            qy = (qy < 0 ? -qy : qy) - (hh - radius);
            const float outside = Length(qx > 0 ? qx : 0.f, qy > 0 ? qy : 0.f);
            const float inside = (qx > qy ? qx : qy) < 0.f ? (qx > qy ? qx : qy) : 0.f;
            const float sd = outside + inside - radius;  // signed distance to the edge
            float a = Clamp01(0.5f - sd);
            if (strokeWidth > 0.f) a -= Clamp01(0.5f - (sd + strokeWidth));
            if (a <= 0.f) continue;
            uint32_t& d = bits_[py * w_ + px];
            d = Mix(d, color, a);
        }
    }
}

void AaCanvas::FillRoundRect(float x, float y, float w, float h, float radius, COLORREF color) {
    Shape(x, y, w, h, radius, 0.f, color);
}

void AaCanvas::StrokeRoundRect(float x, float y, float w, float h, float radius, float width, COLORREF color) {
    Shape(x, y, w, h, radius, width, color);
}

void AaCanvas::Blit(HDC dst, int x, int y) const {
    if (dc_) ::BitBlt(dst, x, y, w_, h_, dc_, 0, 0, SRCCOPY);
}

void MakeCustom(HWND button, CustomKind kind, wchar_t glyph, HFONT iconFont) {
    if (!button) return;
    auto* data = new CustomData{kind, glyph, iconFont};
    if (!::SetWindowSubclass(button, &CustomProc, 1, reinterpret_cast<DWORD_PTR>(data))) {
        delete data;
        return;
    }
    ::InvalidateRect(button, nullptr, FALSE);
}

void SetIconFont(HWND button, HFONT iconFont) {
    DWORD_PTR ref = 0;
    if (button && ::GetWindowSubclass(button, &CustomProc, 1, &ref) && ref) {
        reinterpret_cast<CustomData*>(ref)->iconFont = iconFont;
        ::InvalidateRect(button, nullptr, FALSE);
    }
}

SIZE CustomSize(HWND button, CustomKind kind, HFONT font, UINT dpi, int maxWidth) {
    SIZE s{0, 0};
    switch (kind) {
    case CustomKind::Toggle: {
        SIZE on = MeasureText(font, i18n::Tr(S::ToggleOn), 0);
        SIZE off = MeasureText(font, i18n::Tr(S::ToggleOff), 0);
        s.cx = (on.cx > off.cx ? on.cx : off.cx) + Scale(12 + 40 + 3, dpi);
        s.cy = Scale(32, dpi);
        break;
    }
    case CustomKind::Radio: {
        const int prefix = Scale(20 + 4 + 8, dpi);
        SIZE t = MeasureWindowText(font, button, maxWidth > prefix ? maxWidth - prefix : 0);
        s.cx = t.cx + prefix + Scale(4, dpi);
        s.cy = t.cy + Scale(8, dpi);
        if (s.cy < Scale(28, dpi)) s.cy = Scale(28, dpi);
        break;
    }
    case CustomKind::Link: {
        SIZE t = MeasureWindowText(font, button, 0);
        s.cx = t.cx + Scale(8, dpi);
        s.cy = t.cy + Scale(10, dpi);
        break;
    }
    case CustomKind::Nav: {
        SIZE t = MeasureWindowText(font, button, 0);
        s.cx = t.cx + Scale(12 + 24 + 12 + 12, dpi);
        s.cy = Scale(38, dpi);
        break;
    }
    case CustomKind::Icon: s.cx = s.cy = Scale(32, dpi); break;
    }
    return s;
}

void PaintBackground(HDC dc, const RECT& client, const RECT* cards, int count, UINT dpi) {
    const theme::Palette& p = theme::Colors();
    const int w = client.right - client.left, h = client.bottom - client.top;
    AaCanvas c;
    if (!c.Begin(w, h, p.window)) {
        ::FillRect(dc, &client, theme::WindowBrush());
        return;
    }
    const float r = static_cast<float>(Scale(7, dpi));
    const float b = static_cast<float>(Scale(1, dpi));
    for (int i = 0; i < count; ++i) {
        const RECT& k = cards[i];
        const float x = static_cast<float>(k.left - client.left), y = static_cast<float>(k.top - client.top);
        const float cw = static_cast<float>(k.right - k.left), ch = static_cast<float>(k.bottom - k.top);
        c.FillRoundRect(x, y, cw, ch, r, p.cardBorder);
        c.FillRoundRect(x + b, y + b, cw - 2 * b, ch - 2 * b, r - b, p.card);
    }
    c.Blit(dc, client.left, client.top);
}

namespace {
// Dynamic Annotation: Name_Property_GUID and the AccPropServices CLSID/IID (defined here so that no import library
// is needed for them).
const GUID kNamePropertyGuid = {0x608d3df8, 0x8128, 0x4aa7, {0xa4, 0x28, 0xf5, 0x5e, 0x49, 0x26, 0x72, 0x91}};
const CLSID kClsidAccPropServices = {0xb5f8350b, 0x0548, 0x48b1, {0xa6, 0xee, 0x88, 0xbd, 0x00, 0xb4, 0xa5, 0xe7}};
const IID kIidAccPropServices = {0x6e26e776, 0x04f0, 0x495d, {0x80, 0xe4, 0x33, 0x30, 0x35, 0x2e, 0x31, 0x69}};
}  // namespace

void SetAccessibleName(HWND ctl, const wchar_t* name) {
    ComPtr<IAccPropServices> acc;
    if (!ctl || FAILED(::CoCreateInstance(kClsidAccPropServices, nullptr, CLSCTX_INPROC_SERVER, kIidAccPropServices,
                                          acc.PutVoid())))
        return;
    acc->SetHwndPropStr(ctl, static_cast<DWORD>(OBJID_CLIENT), CHILDID_SELF, kNamePropertyGuid, name);
}

void ClearAccessibleName(HWND ctl) {
    ComPtr<IAccPropServices> acc;
    if (!ctl || FAILED(::CoCreateInstance(kClsidAccPropServices, nullptr, CLSCTX_INPROC_SERVER, kIidAccPropServices,
                                          acc.PutVoid())))
        return;
    MSAAPROPID prop = kNamePropertyGuid;
    acc->ClearHwndProps(ctl, static_cast<DWORD>(OBJID_CLIENT), CHILDID_SELF, &prop, 1);
}

HWND CreateTooltip(HWND owner) {
    HWND tip = ::CreateWindowExW(WS_EX_TOPMOST, TOOLTIPS_CLASSW, nullptr, WS_POPUP | TTS_NOPREFIX | TTS_ALWAYSTIP,
                                 CW_USEDEFAULT, CW_USEDEFAULT, CW_USEDEFAULT, CW_USEDEFAULT, owner, nullptr,
                                 ::GetModuleHandleW(nullptr), nullptr);
    if (tip) {
        theme::ApplyToControl(tip, theme::Control::Tooltip);
        ::SendMessageW(tip, TTM_SETDELAYTIME, TTDT_AUTOPOP, 30000);
    }
    return tip;
}

void AddTooltip(HWND tip, HWND owner, HWND tool, const wchar_t* text, UINT dpi) {
    if (!tip || !tool) return;
    TTTOOLINFOW ti{};
    ti.cbSize = sizeof(ti);
    ti.uFlags = TTF_IDISHWND | TTF_SUBCLASS;
    ti.hwnd = owner;
    ti.uId = reinterpret_cast<UINT_PTR>(tool);
    ti.lpszText = const_cast<wchar_t*>(text);
    ::SendMessageW(tip, TTM_ADDTOOLW, 0, reinterpret_cast<LPARAM>(&ti));
    ::SendMessageW(tip, TTM_SETMAXTIPWIDTH, 0, Scale(360, dpi));
}

namespace {

struct RowIconData {
    wchar_t glyph;
    const Fonts* fonts;
};

LRESULT CALLBACK RowIconProc(HWND h, UINT msg, WPARAM wp, LPARAM lp, UINT_PTR id, DWORD_PTR ref) {
    auto* data = reinterpret_cast<RowIconData*>(ref);
    switch (msg) {
    case WM_ERASEBKGND: return 1;
    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC dc = ::BeginPaint(h, &ps);
        RECT rc;
        ::GetClientRect(h, &rc);
        const theme::Palette& p = theme::Colors();
        ::FillRect(dc, &rc, theme::CardBrush());
        if (HFONT font = data->fonts->rowIcons.Get()) {
            SelectObjectScope sel(dc, font);
            ::SetBkMode(dc, TRANSPARENT);
            ::SetTextColor(dc, IsDimmed(h) ? p.disabled : p.text);
            ::DrawTextW(dc, &data->glyph, 1, &rc, DT_SINGLELINE | DT_CENTER | DT_VCENTER | DT_NOPREFIX);
        }
        ::EndPaint(h, &ps);
        return 0;
    }
    case WM_NCDESTROY:
        ::RemoveWindowSubclass(h, &RowIconProc, id);
        delete data;
        break;
    default: break;
    }
    return ::DefSubclassProc(h, msg, wp, lp);
}

constexpr int kMenuIconDip = 16;     // the glyph
constexpr int kMenuIconBoxDip = 20;  // the bitmap, with room for the highlight of a checked item

}  // namespace

HWND CreateRowIcon(HWND parent, wchar_t glyph, const Fonts* fonts) {
    HWND h = Child(parent, L"STATIC", L"", SS_LEFT | SS_NOPREFIX, 0);
    if (!h) return nullptr;
    auto* data = new RowIconData{glyph, fonts};
    if (!::SetWindowSubclass(h, &RowIconProc, 1, reinterpret_cast<DWORD_PTR>(data))) delete data;
    return h;
}

HBITMAP CreateMenuIcon(wchar_t glyph, UINT dpi, bool checked) {
    const int n = Scale(kMenuIconBoxDip, dpi);
    BITMAPINFO bi{};
    bi.bmiHeader.biSize = sizeof(bi.bmiHeader);
    bi.bmiHeader.biWidth = n;
    bi.bmiHeader.biHeight = -n;  // top-down
    bi.bmiHeader.biPlanes = 1;
    bi.bmiHeader.biBitCount = 32;
    bi.bmiHeader.biCompression = BI_RGB;
    void* bits = nullptr;
    UniqueBitmap bmp(::CreateDIBSection(nullptr, &bi, DIB_RGB_COLORS, &bits, nullptr, 0));
    // Grayscale anti-aliasing, so each pixel's coverage can become its alpha.
    UniqueFont font(CreateIconFont(Scale(kMenuIconDip, dpi), ANTIALIASED_QUALITY));
    HDC dc = ::CreateCompatibleDC(nullptr);
    if (!bmp || !bits || !font || !dc) {
        if (dc) ::DeleteDC(dc);
        return nullptr;
    }
    // A white glyph on black (the DIB starts zeroed).
    {
        SelectObjectScope selBmp(dc, bmp.Get());
        SelectObjectScope selFont(dc, font.Get());
        ::SetBkMode(dc, TRANSPARENT);
        ::SetTextColor(dc, RGB(255, 255, 255));
        RECT rc{0, 0, n, n};
        ::DrawTextW(dc, &glyph, 1, &rc, DT_SINGLELINE | DT_CENTER | DT_VCENTER | DT_NOPREFIX);
        ::GdiFlush();
    }
    ::DeleteDC(dc);

    // The glyph in the menu text colour, over a rounded accent highlight when the item is checked. High contrast
    // uses the selection colours for the highlight so it stays legible.
    const theme::Palette& p = theme::Colors();
    COLORREF fg = p.highContrast ? ::GetSysColor(COLOR_MENUTEXT) : p.text;
    COLORREF bg = p.accent;
    float bgAlpha = p.dark ? 0.45f : 0.3f;
    if (p.highContrast) {
        fg = checked ? ::GetSysColor(COLOR_HIGHLIGHTTEXT) : fg;
        bg = ::GetSysColor(COLOR_HIGHLIGHT);
        bgAlpha = 1.f;
    }
    const float half = static_cast<float>(n) / 2.f, radius = static_cast<float>(Scale(4, dpi));
    auto* px = static_cast<uint32_t*>(bits);
    for (int y = 0; y < n; ++y) {
        for (int x = 0; x < n; ++x) {
            uint32_t& d = px[y * n + x];
            const float ga = static_cast<float>((d >> 8) & 0xFF) / 255.f;  // glyph coverage
            float ba = 0.f;                                                // highlight coverage
            if (checked) {
                float qx = static_cast<float>(x) + 0.5f - half, qy = static_cast<float>(y) + 0.5f - half;
                qx = (qx < 0 ? -qx : qx) - (half - radius);
                qy = (qy < 0 ? -qy : qy) - (half - radius);
                const float inside = (qx > qy ? qx : qy) < 0.f ? (qx > qy ? qx : qy) : 0.f;
                const float sd = Length(qx > 0 ? qx : 0.f, qy > 0 ? qy : 0.f) + inside - radius;
                ba = Clamp01(0.5f - sd) * bgAlpha;
            }
            // Glyph over highlight, premultiplied.
            const float a = ga + ba * (1.f - ga);
            auto channel = [&](int shift) {
                const float f = static_cast<float>((fg >> shift) & 0xFF), b = static_cast<float>((bg >> shift) & 0xFF);
                return static_cast<uint32_t>(f * ga + b * ba * (1.f - ga) + 0.5f);
            };
            d = (static_cast<uint32_t>(a * 255.f + 0.5f) << 24) | (channel(0) << 16) | (channel(8) << 8) | channel(16);
        }
    }
    return bmp.Release();
}

HWND Child(HWND parent, const wchar_t* cls, const wchar_t* text, DWORD style, int id, DWORD exStyle) {
    return ::CreateWindowExW(exStyle, cls, text, WS_CHILD | WS_VISIBLE | style, 0, 0, 0, 0, parent,
                             reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)), ::GetModuleHandleW(nullptr), nullptr);
}

}  // namespace ui
