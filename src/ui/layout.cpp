// DPI-aware layout helpers.
// (C) 2026 Salvatore Meschini. MIT License.
#include "ui/layout.h"

#include "ui/theme.h"
#include "util/wstr.h"

#include <commctrl.h>

namespace ui {

namespace {

// GWLP_USERDATA values of static controls (statics do not use it themselves).
constexpr LONG_PTR kStaticDimmed = 1;
constexpr LONG_PTR kStaticError = 2;

int Max(int a, int b) { return a > b ? a : b; }

bool FontFaceIs(HFONT font, const wchar_t* face) {
    HDC dc = ::CreateCompatibleDC(nullptr);
    if (!dc) return false;
    HGDIOBJ old = ::SelectObject(dc, font);
    wchar_t actual[LF_FACESIZE] = L"";
    ::GetTextFaceW(dc, LF_FACESIZE, actual);
    ::SelectObject(dc, old);
    ::DeleteDC(dc);
    return EqualsI(actual, face);
}

}  // namespace

HFONT CreateIconFont(int pixels, BYTE quality) {
    LOGFONTW ic{};
    ic.lfHeight = -pixels;
    ic.lfWeight = FW_NORMAL;
    ic.lfCharSet = DEFAULT_CHARSET;
    ic.lfQuality = quality;
    CopyStr(ic.lfFaceName, LF_FACESIZE, L"Segoe Fluent Icons");
    HFONT f = ::CreateFontIndirectW(&ic);
    if (f && FontFaceIs(f, L"Segoe Fluent Icons")) return f;
    if (f) ::DeleteObject(f);
    CopyStr(ic.lfFaceName, LF_FACESIZE, L"Segoe MDL2 Assets");  // Windows 10
    return ::CreateFontIndirectW(&ic);
}

void Fonts::Create(UINT newDpi) {
    dpi = newDpi;
    NONCLIENTMETRICSW ncm{};
    ncm.cbSize = sizeof(ncm);
    LOGFONTW lf{};
    if (::SystemParametersInfoForDpi(SPI_GETNONCLIENTMETRICS, sizeof(ncm), &ncm, 0, dpi)) {
        lf = ncm.lfMessageFont;
    } else {
        lf.lfHeight = -::MulDiv(9, static_cast<int>(dpi), 72);
        lf.lfWeight = FW_NORMAL;
        lf.lfCharSet = DEFAULT_CHARSET;
        lf.lfQuality = CLEARTYPE_QUALITY;
        CopyStr(lf.lfFaceName, LF_FACESIZE, L"Segoe UI");
    }
    normal.Reset(::CreateFontIndirectW(&lf));
    LOGFONTW semi = lf;
    semi.lfWeight = FW_SEMIBOLD;
    semibold.Reset(::CreateFontIndirectW(&semi));
    LOGFONTW t = semi;
    t.lfHeight = lf.lfHeight * 5 / 3;
    title.Reset(::CreateFontIndirectW(&t));
    LOGFONTW big = semi;
    big.lfHeight = lf.lfHeight * 2;
    large.Reset(::CreateFontIndirectW(&big));

    icons.Reset(CreateIconFont(-lf.lfHeight * 6 / 5));
    rowIcons.Reset(CreateIconFont(Scale(20, dpi)));
}

SIZE MeasureText(HFONT font, const wchar_t* text, int maxWidth) {
    SIZE out{0, 0};
    HDC dc = ::CreateCompatibleDC(nullptr);
    if (!dc) return out;
    HGDIOBJ old = ::SelectObject(dc, font);
    RECT r{0, 0, maxWidth > 0 ? maxWidth : 32000, 0};
    UINT flags = DT_CALCRECT | DT_EXPANDTABS;
    flags |= maxWidth > 0 ? DT_WORDBREAK : DT_SINGLELINE;
    if (text && *text) {
        ::DrawTextW(dc, text, -1, &r, flags);
    } else {
        TEXTMETRICW tm{};
        ::GetTextMetricsW(dc, &tm);
        r.right = 0;
        r.bottom = tm.tmHeight;
    }
    ::SelectObject(dc, old);
    ::DeleteDC(dc);
    out.cx = r.right - r.left;
    out.cy = r.bottom - r.top;
    return out;
}

SIZE MeasureWindowText(HFONT font, HWND hwnd, int maxWidth) {
    wchar_t buf[1024];
    ::GetWindowTextW(hwnd, buf, 1024);
    return MeasureText(font, buf, maxWidth);
}

int LineHeight(HFONT font) { return MeasureText(font, L"", 0).cy; }

HBRUSH CtlColorStatic(HDC dc, HWND ctl) {
    const theme::Palette& p = theme::Colors();
    const int id = ::GetDlgCtrlID(ctl);
    COLORREF text = p.text;
    bool onCard = true;
    if (id >= kIdCardDescFirst && id < kIdCardDescFirst + kIdRangeSize) text = p.textDim;
    else if (id >= kIdHeaderFirst && id < kIdHeaderFirst + kIdRangeSize) onCard = false;
    else if (id >= kIdWindowDescFirst && id < kIdWindowDescFirst + kIdRangeSize) {
        text = p.textDim;
        onCard = false;
    } else if (id >= kIdErrorFirst && id < kIdErrorFirst + kIdRangeSize) {
        text = p.error;
        onCard = false;
    } else if (id >= kIdCardErrorFirst && id < kIdCardErrorFirst + kIdRangeSize) {
        text = p.error;
    }
    const LONG_PTR state = ::GetWindowLongPtrW(ctl, GWLP_USERDATA);
    if (state == kStaticError) text = p.error;
    if (!::IsWindowEnabled(ctl) || state == kStaticDimmed) text = p.disabled;
    ::SetTextColor(dc, text);
    ::SetBkColor(dc, onCard ? p.card : p.window);
    ::SetBkMode(dc, OPAQUE);
    return onCard ? theme::CardBrush() : theme::WindowBrush();
}

HBRUSH CtlColorEdit(HDC dc) {
    const theme::Palette& p = theme::Colors();
    if (p.highContrast || !p.dark) {
        ::SetTextColor(dc, ::GetSysColor(COLOR_WINDOWTEXT));
        ::SetBkColor(dc, ::GetSysColor(COLOR_WINDOW));
        return ::GetSysColorBrush(COLOR_WINDOW);
    }
    ::SetTextColor(dc, p.text);
    ::SetBkColor(dc, p.card);
    return theme::CardBrush();
}

void SetDimmed(HWND ctl, bool dimmed) {
    if (!ctl) return;
    ::SetWindowLongPtrW(ctl, GWLP_USERDATA, dimmed ? kStaticDimmed : 0);
    ::InvalidateRect(ctl, nullptr, TRUE);
}

bool IsDimmed(HWND ctl) { return ctl && ::GetWindowLongPtrW(ctl, GWLP_USERDATA) == kStaticDimmed; }

void SetError(HWND ctl, bool error) {
    if (!ctl) return;
    ::SetWindowLongPtrW(ctl, GWLP_USERDATA, error ? kStaticError : 0);
    ::InvalidateRect(ctl, nullptr, TRUE);
}

void Place(HWND ctl, int x, int y, int w, int h) {
    if (ctl) ::SetWindowPos(ctl, nullptr, x, y, w, h, SWP_NOZORDER | SWP_NOACTIVATE);
}

void SetFontForChildren(HWND parent, HFONT font) {
    for (HWND c = ::GetWindow(parent, GW_CHILD); c; c = ::GetWindow(c, GW_HWNDNEXT)) {
        ::SendMessageW(c, WM_SETFONT, reinterpret_cast<WPARAM>(font), FALSE);
        if (::GetWindowLongPtrW(c, GWL_EXSTYLE) & WS_EX_CONTROLPARENT) SetFontForChildren(c, font);
    }
}

Stack::Stack(HFONT font, UINT dpi, int left, int width, int top)
    : font_(font), dpi_(dpi), left_(left), width_(width), y_(top) {
    padH_ = S(16);
    padV_ = S(12);
    rowGap_ = S(12);
}

void Stack::Text(HWND h, HFONT font, int gapAfterDip) {
    if (!h) return;
    const SIZE s = MeasureWindowText(font, h, width_ - S(4));
    Place(h, left_ + S(2), y_, width_ - S(4), s.cy);
    y_ += s.cy + S(gapAfterDip);
}

void Stack::BeginCard() {
    cardTop_ = y_;
    y_ += padV_;
    inCard_ = true;
    lastGap_ = 0;
}

void Stack::EndCard() {
    if (!inCard_) return;
    y_ -= lastGap_;  // the last element's trailing gap is replaced by the card padding
    y_ += padV_;
    if (cardCount_ < kMaxCards) cards_[cardCount_++] = {left_, cardTop_, left_ + width_, y_};
    y_ += S(16);
    inCard_ = false;
}

void Stack::Row(HWND title, HWND desc, HWND extra, HWND ctl, int ctlW, int ctlH, HWND spinBuddy, HWND icon) {
    const int innerW = InnerWidth(), x0 = InnerLeft();
    const int gap = S(16);
    const int iconW = icon ? S(24) : 0;  // a 20 px glyph with a little air
    const int textX = x0 + (icon ? iconW + S(14) : 0);
    const int textW = Max(innerW - ctlW - gap - (textX - x0), S(80));
    const SIZE ts = title ? MeasureWindowText(font_, title, textW) : SIZE{0, 0};
    const SIZE ds = desc ? MeasureWindowText(font_, desc, textW) : SIZE{0, 0};
    // WS_VISIBLE itself: IsWindowVisible is false for every child while the window is still hidden.
    const bool showExtra = extra && (::GetWindowLongPtrW(extra, GWL_STYLE) & WS_VISIBLE);
    const SIZE es = showExtra ? MeasureWindowText(font_, extra, textW) : SIZE{0, 0};
    const int textH = ts.cy + (ds.cy ? S(2) + ds.cy : 0) + (es.cy ? S(2) + es.cy : 0);

    // Combo boxes: the height passed is the closed height plus the drop-down height; the closed height follows the
    // font. The list gets room for every item, so it never scrolls (Windows still keeps it on the monitor).
    // Common Controls 6 sizes the list by CB_SETMINVISIBLE (default 30 items) rather than the height, so set both.
    int realH = ctlH;
    bool combo = false;
    if (ctl) {
        wchar_t cls[16];
        ::GetClassNameW(ctl, cls, 16);
        combo = EqualsI(cls, L"ComboBox");
        if (combo) {
            RECT r{};
            ::GetWindowRect(ctl, &r);
            const int closedH = r.bottom - r.top;
            const int count = Max(static_cast<int>(::SendMessageW(ctl, CB_GETCOUNT, 0, 0)), 1);
            const int itemH = Max(static_cast<int>(::SendMessageW(ctl, CB_GETITEMHEIGHT, 0, 0)), 1);
            ::SendMessageW(ctl, CB_SETMINVISIBLE, static_cast<WPARAM>(count), 0);
            Place(ctl, x0 + innerW - ctlW, y_, ctlW, closedH + count * itemH + 2);  // + the list's 1px border
            ::GetWindowRect(ctl, &r);
            realH = r.bottom - r.top;
        }
    }
    const int rowH = Max(textH, realH);
    int ty = y_ + (rowH - textH) / 2;
    if (icon) Place(icon, x0, y_ + (rowH - iconW) / 2, iconW, iconW);
    if (title) {
        Place(title, textX, ty, textW, ts.cy);
        ty += ts.cy + S(2);
    }
    if (desc) {
        Place(desc, textX, ty, textW, ds.cy);
        ty += ds.cy + S(2);
    }
    if (showExtra) Place(extra, textX, ty, textW, es.cy);
    if (ctl) {
        Place(ctl, x0 + innerW - ctlW, y_ + (rowH - realH) / 2, ctlW, combo ? S(320) : ctlH);
        if (spinBuddy) ::SendMessageW(spinBuddy, UDM_SETBUDDY, reinterpret_cast<WPARAM>(ctl), 0);
    }
    y_ += rowH + rowGap_;
    lastGap_ = rowGap_;
}

void Stack::Full(HWND ctl, int h, int gapAfterDip) {
    Place(ctl, InnerLeft(), y_, InnerWidth(), h);
    lastGap_ = S(gapAfterDip);
    y_ += h + lastGap_;
}

}  // namespace ui
