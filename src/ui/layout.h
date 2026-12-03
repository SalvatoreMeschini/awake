// DPI-aware code layout helpers: fonts, text measurement, control colours and a vertical stack builder
// for card-based pages.
// (C) 2026 Salvatore Meschini. MIT License.
#pragma once

#include "util/win.h"
#include "util/handles.h"

namespace ui {

inline int Scale(int dip, UINT dpi) { return ::MulDiv(dip, static_cast<int>(dpi), 96); }

// The system message font (Segoe UI Variable on Windows 11, Segoe UI on Windows 10) at a given DPI, plus the
// derived fonts the windows use.
struct Fonts {
    UniqueFont normal;
    UniqueFont semibold;  // section headers
    UniqueFont title;     // page titles
    UniqueFont large;     // the app name in About
    UniqueFont icons;     // Segoe Fluent Icons (Windows 11) or Segoe MDL2 Assets (Windows 10)
    UniqueFont rowIcons;  // the same icon font at 20 px, for the icons next to setting rows
    UINT dpi = 96;
    void Create(UINT dpi);
};

// The icon font (Segoe Fluent Icons, or Segoe MDL2 Assets on Windows 10) with glyphs 'pixels' high.
HFONT CreateIconFont(int pixels, BYTE quality = CLEARTYPE_QUALITY);

// Measures text drawn with 'font'. maxWidth > 0 wraps words (like a SS_LEFT static). '&' is a mnemonic prefix.
SIZE MeasureText(HFONT font, const wchar_t* text, int maxWidth);
SIZE MeasureWindowText(HFONT font, HWND hwnd, int maxWidth);
int LineHeight(HFONT font);

// Control ID ranges that select colours in CtlColorStatic.
enum : int {
    kIdCardTitleFirst = 2000,   // primary text on a card
    kIdCardDescFirst = 3000,    // secondary text on a card
    kIdHeaderFirst = 4000,      // primary text on the window background (headers)
    kIdWindowDescFirst = 5000,  // secondary text on the window background
    kIdErrorFirst = 6000,       // error text on the window background
    kIdCardErrorFirst = 7000,   // error text on a card
    kIdRangeSize = 1000,
};

// Handles WM_CTLCOLORSTATIC/WM_CTLCOLORBTN for our ID ranges. Returns the background brush.
HBRUSH CtlColorStatic(HDC dc, HWND ctl);
// Handles WM_CTLCOLOREDIT/WM_CTLCOLORLISTBOX (dark mode edit fields and combo drop-downs).
HBRUSH CtlColorEdit(HDC dc);

// Static text is never disabled (Windows draws disabled statics embossed and ignores our colours); it is dimmed.
void SetDimmed(HWND ctl, bool dimmed);
bool IsDimmed(HWND ctl);
// Switches a static between its normal colour and the error colour (descriptions that double as messages).
void SetError(HWND ctl, bool error);

// Positions a child control in client coordinates.
void Place(HWND ctl, int x, int y, int w, int h);

// Applies a font to every child of 'parent' (recursively for container windows such as pages).
void SetFontForChildren(HWND parent, HFONT font);

// Lays out a page top to bottom: headers and paragraphs on the window background, and rounded cards whose rows
// put a title and a description on one side and a control on the other. Measures every text with the real font,
// so long translations wrap instead of being cut.
class Stack {
public:
    static constexpr int kMaxCards = 8;

    Stack(HFONT font, UINT dpi, int left, int width, int top);

    int S(int dip) const { return Scale(dip, dpi_); }
    int Y() const { return y_; }
    int Left() const { return left_; }
    int Width() const { return width_; }
    // Inside a card: the content area.
    int InnerLeft() const { return left_ + padH_; }
    int InnerWidth() const { return width_ - 2 * padH_; }

    // A full-width line of text (header or paragraph) on the background.
    void Text(HWND h, HFONT font, int gapAfterDip);
    void Gap(int dip) {
        y_ += S(dip);
        lastGap_ = 0;
    }
    void Advance(int px) {
        y_ += px;
        lastGap_ = 0;
    }

    void BeginCard();
    void EndCard();
    // A card row. 'extra' is an optional second description line (shown only when visible). The control is
    // right-aligned (mirrored automatically in right-to-left windows) and vertically centred.
    // 'icon' (from CreateRowIcon) goes before the texts, vertically centred.
    void Row(HWND title, HWND desc, HWND extra, HWND ctl, int ctlW, int ctlH, HWND spinBuddy = nullptr,
             HWND icon = nullptr);
    // A full-width control inside the card.
    void Full(HWND ctl, int h, int gapAfterDip = 4);

    const RECT* Cards() const { return cards_; }
    int CardCount() const { return cardCount_; }

private:
    HFONT font_;
    UINT dpi_;
    int left_, width_, y_;
    int padH_, padV_, rowGap_;
    int cardTop_ = 0;
    bool inCard_ = false;
    int lastGap_ = 0;  // the gap added after the last element of the card
    RECT cards_[kMaxCards]{};
    int cardCount_ = 0;
};

}  // namespace ui
