// The weekly planner: a custom control, 7 days x 48 half-hour slots, painted with Direct2D + DirectWrite.
// It edits a schedule::WeekMask owned by its parent and reports changes with WM_COMMAND (Planner::kChanged).
// (C) 2026 Salvatore Meschini. MIT License.
#pragma once

#include "core/schedule.h"
#include "util/comptr.h"

#include <d2d1_1.h>
#include <dwrite.h>
#include <dxgi1_2.h>
#include <oleacc.h>

class Planner {
public:
    Planner() = default;
    ~Planner() {
        if (hwnd_) ::DestroyWindow(hwnd_);
    }
    Planner(const Planner&) = delete;
    Planner& operator=(const Planner&) = delete;

    static constexpr WORD kChanged = 0x4001;  // WM_COMMAND notification code sent to the parent

    bool Create(HWND parent, int id, schedule::WeekMask* mask);
    HWND Hwnd() const { return hwnd_; }
    void Refresh();  // the mask changed from outside
    // The days that "Copy to working days" fills.
    void SetWorkDays(schedule::DayMask days) { workDays_ = days; }
    // The Work week preset's label, e.g. "&Work week (Sun–Thu, 09:00–17:00)", in the user's day and time formats.
    void WorkWeekLabel(schedule::DayMask days, wchar_t* out, size_t cap) const;
    void OnThemeChanged();
    // True while the planner draws with a hardware (GPU) render target.
    bool UsingHardware() const { return context_.Get() != nullptr; }
    // Releases the process-wide Direct2D/DirectWrite factories (call before CoUninitialize, with no planner left).
    static void ReleaseShared();

private:
    static LRESULT CALLBACK Proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp);
    LRESULT OnMessage(UINT msg, WPARAM wp, LPARAM lp);

    struct Geometry {
        float width, height;  // DIPs
        float labelW, headerH, gridX, gridY, cellW, cellH;
        bool fullNames;  // full day names fit; otherwise abbreviations
    };
    Geometry Measure() const;
    bool CreateDeviceResources();
    bool CreateHardwareTarget();
    bool CreateBackBuffer();
    void DiscardDeviceResources();
    ID2D1RenderTarget* Target() const;
    void CreateTextFormats();
    void Render();
    float MirrorX(const Geometry& g, float x, float w) const { return rtl_ ? g.width - x - w : x; }

    // Hit testing in client pixels. Returns false outside the grid; sets day row/slot or a label hit.
    enum class Hit { None, Cell, DayLabel, HourLabel };
    Hit HitTest(int px, int py, int& row, int& slot) const;
    int DayOfRow(int row) const { return (firstDay_ + row) % schedule::kDays; }

    void SetCell(int row, int slot, bool on);
    void PaintLine(int row0, int slot0, int row1, int slot1, bool on);
    void Changed();
    void MoveFocus(int dRow, int dSlot, bool extend, bool absoluteStart = false, bool absoluteEnd = false);
    void ToggleSelection();
    void DescribeCell(int row, int slot, wchar_t* out, size_t cap, bool withState) const;
    void UpdateAccessibleName();
    void UpdateTooltip(int row, int slot);
    void ShowDayMenu(int row, POINT screen);
    void LoadLabels();
    float Dpi() const;

    HWND hwnd_ = nullptr;
    HWND parent_ = nullptr;
    HWND tip_ = nullptr;
    schedule::WeekMask* mask_ = nullptr;
    int firstDay_ = 0;  // Monday-based index of the locale's first day of the week
    schedule::DayMask workDays_ = schedule::kMondayToFriday;
    bool rtl_ = false;
    bool use24h_ = true;
    wchar_t dayNames_[7][64]{};
    wchar_t dayAbbrev_[7][32]{};
    wchar_t hourLabels_[24][24]{};

    int focusRow_ = 0, focusSlot_ = 18;
    int anchorRow_ = 0, anchorSlot_ = 18;
    int hoverRow_ = -1, hoverSlot_ = -1;
    bool hasFocus_ = false;
    bool hardware_ = false;
    enum class Drag { None, Left, Right } drag_ = Drag::None;
    bool dragValue_ = false;
    bool rightMoved_ = false;
    int dragRow_ = 0, dragSlot_ = 0;
    int lastTipRow_ = -2, lastTipSlot_ = -2;

    // Hardware: a Direct2D device context drawing into a flip-model swap chain (shared Direct3D 11 device).
    ComPtr<ID2D1DeviceContext> context_;
    ComPtr<IDXGISwapChain1> swapChain_;
    ComPtr<ID2D1Bitmap1> backBuffer_;
    // Software fallback: a classic HWND render target on Direct2D's software rasteriser.
    ComPtr<ID2D1HwndRenderTarget> hwndTarget_;
    ComPtr<ID2D1SolidColorBrush> brush_;
    ComPtr<IDWriteTextFormat> labelFormat_;
    ComPtr<IDWriteTextFormat> labelBoldFormat_;
    ComPtr<IDWriteTextFormat> hourFormat_;
    ComPtr<IAccPropServices> acc_;
};
