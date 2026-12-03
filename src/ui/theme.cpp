// Theme handling. All undocumented uxtheme usage is isolated here and degrades to light mode when unavailable.
// (C) 2026 Salvatore Meschini. MIT License.
#include "ui/theme.h"

#include "util/handles.h"

#include <dwmapi.h>
#include <uxtheme.h>

namespace theme {

namespace {

// Undocumented uxtheme exports (by ordinal), available since Windows 10 1809.
enum class AppMode { Default = 0, AllowDark = 1, ForceDark = 2, ForceLight = 3 };
using FnSetPreferredAppMode = int(WINAPI*)(int);             // 135 (1903+); 1809: AllowDarkModeForApp(BOOL)
using FnAllowDarkModeForWindow = BOOL(WINAPI*)(HWND, BOOL);  // 133
using FnRefreshImmersiveColorPolicyState = void(WINAPI*)();  // 104
using FnFlushMenuThemes = void(WINAPI*)();                   // 136

struct State {
    bool initialised = false;
    DWORD build = 0;
    FnSetPreferredAppMode setPreferredAppMode = nullptr;
    FnAllowDarkModeForWindow allowDarkModeForWindow = nullptr;
    FnRefreshImmersiveColorPolicyState refreshPolicy = nullptr;
    FnFlushMenuThemes flushMenuThemes = nullptr;
    bool darkApiOk = false;

    Theme pref = Theme::System;
    Palette pal{};
    UniqueBrush windowBrush, cardBrush;
} g;

#ifndef DWMWA_USE_IMMERSIVE_DARK_MODE
#define DWMWA_USE_IMMERSIVE_DARK_MODE 20
#endif
#ifndef DWMWA_WINDOW_CORNER_PREFERENCE
#define DWMWA_WINDOW_CORNER_PREFERENCE 33
#endif
constexpr DWORD kDwmUseDarkModeBefore20H1 = 19;
constexpr DWORD kDwmRoundCorners = 2;  // DWMWCP_ROUND

DWORD WindowsBuild() {
    using FnRtlGetVersion = LONG(WINAPI*)(OSVERSIONINFOW*);
    HMODULE ntdll = ::GetModuleHandleW(L"ntdll.dll");
    if (!ntdll) return 0;
    auto fn = reinterpret_cast<FnRtlGetVersion>(reinterpret_cast<void*>(::GetProcAddress(ntdll, "RtlGetVersion")));
    if (!fn) return 0;
    OSVERSIONINFOW vi{};
    vi.dwOSVersionInfoSize = sizeof(vi);
    return fn(&vi) == 0 ? vi.dwBuildNumber : 0;
}

template <typename T>
T Ordinal(HMODULE mod, WORD n) {
    return reinterpret_cast<T>(reinterpret_cast<void*>(::GetProcAddress(mod, MAKEINTRESOURCEA(n))));
}

bool SystemPrefersDark() {
    DWORD value = 1, size = sizeof(value);
    if (::RegGetValueW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",
                       L"AppsUseLightTheme", RRF_RT_REG_DWORD, nullptr, &value, &size) != ERROR_SUCCESS)
        return false;
    return value == 0;
}

bool HighContrastOn() {
    HIGHCONTRASTW hc{};
    hc.cbSize = sizeof(hc);
    return ::SystemParametersInfoW(SPI_GETHIGHCONTRAST, sizeof(hc), &hc, 0) && (hc.dwFlags & HCF_HIGHCONTRASTON);
}

int Luminance(COLORREF c) {  // 0..255, perceptual
    return (GetRValue(c) * 299 + GetGValue(c) * 587 + GetBValue(c) * 114) / 1000;
}

COLORREF AccentColor(bool dark) {
    DWORD argb = 0;
    BOOL opaque = FALSE;
    COLORREF c = RGB(0, 95, 184);  // Windows default blue
    if (SUCCEEDED(::DwmGetColorizationColor(&argb, &opaque)))
        c = RGB((argb >> 16) & 0xFF, (argb >> 8) & 0xFF, argb & 0xFF);
    // Keep enough contrast with the background, as Windows does with its light/dark accent variants.
    if (dark) {
        while (Luminance(c) < 110) c = Blend(c, RGB(255, 255, 255), 25);
    } else {
        while (Luminance(c) > 150) c = Blend(c, RGB(0, 0, 0), 20);
    }
    return c;
}

Palette Compute() {
    Palette p{};
    p.highContrast = HighContrastOn();
    if (p.highContrast) {
        p.dark = false;
        p.window = ::GetSysColor(COLOR_WINDOW);
        p.card = ::GetSysColor(COLOR_WINDOW);
        p.cardBorder = ::GetSysColor(COLOR_WINDOWTEXT);
        p.text = ::GetSysColor(COLOR_WINDOWTEXT);
        p.textDim = ::GetSysColor(COLOR_WINDOWTEXT);
        p.disabled = ::GetSysColor(COLOR_GRAYTEXT);
        p.accent = ::GetSysColor(COLOR_HIGHLIGHT);
        p.accentText = ::GetSysColor(COLOR_HIGHLIGHTTEXT);
        p.controlStroke = ::GetSysColor(COLOR_WINDOWTEXT);
        p.controlHover = ::GetSysColor(COLOR_WINDOW);
        p.cellOff = ::GetSysColor(COLOR_WINDOW);
        p.cellOffHover = ::GetSysColor(COLOR_HIGHLIGHT);
        p.focus = ::GetSysColor(COLOR_WINDOWTEXT);
        p.error = ::GetSysColor(COLOR_WINDOWTEXT);
        p.link = ::GetSysColor(COLOR_HOTLIGHT);
        p.subtle = ::GetSysColor(COLOR_WINDOW);
        p.subtleSelected = ::GetSysColor(COLOR_HIGHLIGHT);
        return p;
    }
    p.dark = g.pref == Theme::Dark || (g.pref == Theme::System && SystemPrefersDark());
    if (p.dark) {
        p.window = RGB(0x20, 0x20, 0x20);
        p.card = RGB(0x2B, 0x2B, 0x2B);
        p.cardBorder = RGB(0x3A, 0x3A, 0x3A);
        p.text = RGB(0xFF, 0xFF, 0xFF);
        p.textDim = RGB(0xC8, 0xC8, 0xC8);
        p.disabled = RGB(0x78, 0x78, 0x78);
        p.controlStroke = RGB(0xA0, 0xA0, 0xA0);
        p.controlHover = RGB(0x34, 0x34, 0x34);
        p.cellOff = RGB(0x3B, 0x3B, 0x3B);
        p.cellOffHover = RGB(0x4C, 0x4C, 0x4C);
        p.focus = RGB(0xFF, 0xFF, 0xFF);
        p.error = RGB(0xFF, 0x99, 0xA4);
        p.subtle = RGB(0x2D, 0x2D, 0x2D);
        p.subtleSelected = RGB(0x32, 0x32, 0x32);
    } else {
        p.window = RGB(0xF3, 0xF3, 0xF3);
        p.card = RGB(0xFF, 0xFF, 0xFF);
        p.cardBorder = RGB(0xE5, 0xE5, 0xE5);
        p.text = RGB(0x1B, 0x1B, 0x1B);
        p.textDim = RGB(0x5C, 0x5C, 0x5C);
        p.disabled = RGB(0xA0, 0xA0, 0xA0);
        p.controlStroke = RGB(0x86, 0x86, 0x86);
        p.controlHover = RGB(0xF5, 0xF5, 0xF5);
        p.cellOff = RGB(0xE8, 0xE8, 0xE8);
        p.cellOffHover = RGB(0xD4, 0xD4, 0xD4);
        p.focus = RGB(0x1B, 0x1B, 0x1B);
        p.error = RGB(0xC4, 0x2B, 0x1C);
        p.subtle = RGB(0xE9, 0xE9, 0xE9);
        p.subtleSelected = RGB(0xE5, 0xE5, 0xE5);
    }
    p.accent = AccentColor(p.dark);
    p.accentText = Luminance(p.accent) > 140 ? RGB(0, 0, 0) : RGB(255, 255, 255);
    p.link = p.accent;
    return p;
}

bool SamePalette(const Palette& a, const Palette& b) {
    return a.window == b.window && a.card == b.card && a.accent == b.accent && a.text == b.text && a.dark == b.dark &&
           a.highContrast == b.highContrast && a.cardBorder == b.cardBorder;
}

void ApplyAppMode() {
    if (!g.darkApiOk) return;
    AppMode mode = AppMode::ForceLight;
    if (!g.pal.highContrast) {
        if (g.pref == Theme::Dark) mode = AppMode::ForceDark;
        else if (g.pref == Theme::System) mode = AppMode::AllowDark;
    }
    if (g.build < 18362) {
        // 1809: ordinal 135 is AllowDarkModeForApp(BOOL).
        g.setPreferredAppMode(mode == AppMode::AllowDark || mode == AppMode::ForceDark ? 1 : 0);
    } else {
        g.setPreferredAppMode(static_cast<int>(mode));
    }
    g.refreshPolicy();
    g.flushMenuThemes();
}

}  // namespace

COLORREF Blend(COLORREF a, COLORREF b, int pct) {
    auto mix = [pct](int x, int y) { return static_cast<BYTE>(x + (y - x) * pct / 100); };
    return RGB(mix(GetRValue(a), GetRValue(b)), mix(GetGValue(a), GetGValue(b)), mix(GetBValue(a), GetBValue(b)));
}

void Init() {
    if (g.initialised) return;
    g.initialised = true;
    g.build = WindowsBuild();
    if (g.build >= 17763) {
        HMODULE ux = ::LoadLibraryExW(L"uxtheme.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
        if (ux) {
            g.setPreferredAppMode = Ordinal<FnSetPreferredAppMode>(ux, 135);
            g.allowDarkModeForWindow = Ordinal<FnAllowDarkModeForWindow>(ux, 133);
            g.refreshPolicy = Ordinal<FnRefreshImmersiveColorPolicyState>(ux, 104);
            g.flushMenuThemes = Ordinal<FnFlushMenuThemes>(ux, 136);
            g.darkApiOk = g.setPreferredAppMode && g.allowDarkModeForWindow && g.refreshPolicy && g.flushMenuThemes;
            // uxtheme stays loaded for the life of the process (it is already mapped by comctl32 anyway).
        }
    }
    Refresh();
}

bool Refresh() {
    Palette p = Compute();
    if (!g.darkApiOk && !p.highContrast && p.dark) {
        // Without the dark-mode API, menus and controls would be light: stay consistent and use light mode.
        Theme saved = g.pref;
        g.pref = Theme::Light;
        p = Compute();
        g.pref = saved;
    }
    bool changed = !SamePalette(p, g.pal) || !g.windowBrush;
    g.pal = p;
    if (changed) {
        g.windowBrush.Reset(::CreateSolidBrush(p.window));
        g.cardBrush.Reset(::CreateSolidBrush(p.card));
    }
    ApplyAppMode();
    return changed;
}

bool SetPreference(Theme pref) {
    g.pref = pref;
    return Refresh();
}

const Palette& Colors() { return g.pal; }
bool IsDark() { return g.pal.dark; }
bool IsHighContrast() { return g.pal.highContrast; }
HBRUSH WindowBrush() { return g.windowBrush.Get(); }
HBRUSH CardBrush() { return g.cardBrush.Get(); }

void ApplyToWindow(HWND hwnd) {
    const BOOL dark = g.pal.dark ? TRUE : FALSE;
    if (g.darkApiOk) g.allowDarkModeForWindow(hwnd, dark);
    if (FAILED(::DwmSetWindowAttribute(hwnd, DWMWA_USE_IMMERSIVE_DARK_MODE, &dark, sizeof(dark))))
        ::DwmSetWindowAttribute(hwnd, kDwmUseDarkModeBefore20H1, &dark, sizeof(dark));
    const DWORD corners = kDwmRoundCorners;  // ignored before Windows 11
    ::DwmSetWindowAttribute(hwnd, DWMWA_WINDOW_CORNER_PREFERENCE, &corners, sizeof(corners));
}

void ApplyToControl(HWND ctl, Control kind) {
    if (!ctl) return;
    const bool dark = g.pal.dark && !g.pal.highContrast;
    if (g.darkApiOk) g.allowDarkModeForWindow(ctl, dark ? TRUE : FALSE);
    const wchar_t* sub = nullptr;
    if (dark) {
        switch (kind) {
        case Control::Edit:
        case Control::Combo: sub = L"DarkMode_CFD"; break;
        case Control::Button:
        case Control::Tooltip:
        case Control::Spin:
        case Control::ListView: sub = L"DarkMode_Explorer"; break;
        }
    } else if (!g.pal.highContrast && (kind == Control::Button || kind == Control::ListView)) {
        sub = L"Explorer";
    }
    ::SetWindowTheme(ctl, sub, nullptr);
    ::SendMessageW(ctl, WM_THEMECHANGED, 0, 0);
}

void ApplyMenus() { ApplyAppMode(); }

}  // namespace theme
