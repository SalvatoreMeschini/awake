// Custom-painted controls: Windows 11-style toggle switches and radio buttons (real BS_AUTOCHECKBOX /
// BS_AUTORADIOBUTTON buttons, subclassed, so keyboard handling and accessibility stay native), link buttons,
// anti-aliased cards, and tooltips.
// (C) 2026 Salvatore Meschini. MIT License.
#pragma once

#include "util/win.h"
#include "util/handles.h"

#include <cstdint>

namespace ui {

struct Fonts;

// A small anti-aliased software canvas (opaque, 32-bpp) for rounded shapes; GDI has no anti-aliasing.
class AaCanvas {
public:
    AaCanvas() = default;
    ~AaCanvas();
    AaCanvas(const AaCanvas&) = delete;
    AaCanvas& operator=(const AaCanvas&) = delete;

    bool Begin(int width, int height, COLORREF background);
    void FillRoundRect(float x, float y, float w, float h, float radius, COLORREF color);
    void StrokeRoundRect(float x, float y, float w, float h, float radius, float width, COLORREF color);
    void FillCircle(float cx, float cy, float r, COLORREF color) {
        FillRoundRect(cx - r, cy - r, 2 * r, 2 * r, r, color);
    }
    void Blit(HDC dst, int x, int y) const;
    HDC Dc() const { return dc_; }

private:
    void Shape(float x, float y, float w, float h, float radius, float strokeWidth, COLORREF color);
    UniqueBitmap bmp_;
    HDC dc_ = nullptr;
    HGDIOBJ old_ = nullptr;
    uint32_t* bits_ = nullptr;
    int w_ = 0, h_ = 0;
};

enum class CustomKind : uint8_t { Toggle, Radio, Link, Nav, Icon };

// Subclasses a button and paints it as a toggle switch, a radio button or a link.
// Toggle: BS_AUTOCHECKBOX; its window text is the accessible name, the visible text is "On"/"Off".
// Radio: BS_AUTORADIOBUTTON; the window text is drawn next to the circle (wrapping if needed).
// Link: BS_PUSHBUTTON; drawn as accent-coloured text.
// Nav: BS_AUTORADIOBUTTON; a navigation tab (glyph + text, accent pill when selected), on the window background.
// Icon: BS_PUSHBUTTON; a square button showing only 'glyph' on a card; its window text is the accessible name.
// 'glyph' is a Segoe Fluent Icons / MDL2 Assets code point drawn with 'iconFont' (Nav and Icon only).
void MakeCustom(HWND button, CustomKind kind, wchar_t glyph = 0, HFONT iconFont = nullptr);
// Updates the icon font (after a DPI change).
void SetIconFont(HWND button, HFONT iconFont);
// Natural size of a custom control at a DPI; for radios maxWidth wraps the text.
SIZE CustomSize(HWND button, CustomKind kind, HFONT font, UINT dpi, int maxWidth);

// Paints rounded cards (with a 1 px border) on the window background into 'dc'. 'cards' are client rects.
void PaintBackground(HDC dc, const RECT& client, const RECT* cards, int count, UINT dpi);

// Sets or clears the accessible name of a control (Dynamic Annotation). Clear it before the control is destroyed.
// Needs COM on the calling thread.
void SetAccessibleName(HWND ctl, const wchar_t* name);
void ClearAccessibleName(HWND ctl);

HWND CreateTooltip(HWND owner);
void AddTooltip(HWND tip, HWND owner, HWND tool, const wchar_t* text, UINT dpi);

// The icon in front of a setting row: a static control that paints 'glyph' (a Segoe Fluent Icons / MDL2 Assets
// code point) from fonts->rowIcons on a card. It follows ui::SetDimmed like the row's title. It has no text, so
// screen readers skip it: the title next to it says what the row is. 'fonts' must outlive the control.
HWND CreateRowIcon(HWND parent, wchar_t glyph, const Fonts* fonts);

// A popup menu icon: 'glyph' rendered in the menu text colour of the current theme into a 32-bpp bitmap with
// premultiplied alpha, for MENUITEMINFO::hbmpItem. Themed menus draw such bitmaps as they are, while
// HBMMENU_CALLBACK would switch the whole menu back to the classic look. The caller deletes the bitmap after the
// menu is gone. Windows draws no check mark next to an item bitmap, so a 'checked' icon sits on a rounded
// accent highlight instead.
HBITMAP CreateMenuIcon(wchar_t glyph, UINT dpi, bool checked = false);

// Creates a child control. 'cls' is a system class name (L"BUTTON", L"STATIC", L"EDIT", L"COMBOBOX", ...).
HWND Child(HWND parent, const wchar_t* cls, const wchar_t* text, DWORD style, int id, DWORD exStyle = 0);

}  // namespace ui
