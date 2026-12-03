// Light/dark/high-contrast theme: palette, undocumented uxtheme dark mode, DWM window attributes.
// (C) 2026 Salvatore Meschini. MIT License.
#pragma once

#include "util/win.h"
#include "core/settings.h"

namespace theme {

struct Palette {
    COLORREF window;         // window background
    COLORREF card;           // card background
    COLORREF cardBorder;     // 1 px card border
    COLORREF text;           // primary text
    COLORREF textDim;        // secondary text (descriptions)
    COLORREF disabled;       // disabled text and controls
    COLORREF accent;         // accent fill (toggle on, active cells, links)
    COLORREF accentText;     // text/thumb drawn on the accent
    COLORREF controlStroke;  // outline of an "off" toggle / radio
    COLORREF controlHover;   // hover fill for custom controls
    COLORREF cellOff;        // inactive planner cell
    COLORREF cellOffHover;
    COLORREF focus;  // focus rectangle
    COLORREF error;
    COLORREF link;
    COLORREF subtle;          // hover fill of navigation items and icon buttons
    COLORREF subtleSelected;  // fill of the selected navigation item
    bool dark;
    bool highContrast;
};

enum class Control { Button, Edit, Combo, Tooltip, Spin, ListView };

void Init();
// Sets the user's preference (System/Light/Dark) and recomputes. Returns true if the effective look changed.
bool SetPreference(Theme pref);
// Re-reads system state (dark mode, high contrast, accent colour). Returns true if anything changed.
bool Refresh();

const Palette& Colors();
bool IsDark();
bool IsHighContrast();

HBRUSH WindowBrush();
HBRUSH CardBrush();

// Dark title bar and rounded corners on a top-level window; also opts the window into dark controls.
void ApplyToWindow(HWND hwnd);
void ApplyToControl(HWND ctl, Control kind);
// Applies the menu theme to the next popup menu (dark/light) with the app-mode API.
void ApplyMenus();

COLORREF Blend(COLORREF a, COLORREF b, int percentB);

}  // namespace theme
