// Settings window.
// (C) 2026 Salvatore Meschini. MIT License.
#include "ui/settings/settings_window.h"

#include "app/app.h"
#include "system/autostart.h"
#include "ui/controls.h"
#include "ui/settings/pages.h"
#include "ui/theme.h"

namespace {

constexpr const wchar_t* kClass = L"Awake.Settings";
constexpr int kIdNavFirst = 1001;

struct NavItem {
    S label;
    wchar_t glyph;  // Segoe Fluent Icons / MDL2 Assets
};
constexpr NavItem kNav[kPageCount] = {
    {S::TabGeneral, 0xE713},    // Settings
    {S::TabKeepAwake, 0xE7E8},  // Power button
    {S::TabPause, 0xE769},      // Pause
    {S::TabDurations, 0xE916},  // Stopwatch
    {S::TabSchedule, 0xE787},   // Calendar
};

int Max(int a, int b) { return a > b ? a : b; }

}  // namespace

SettingsWindow::SettingsWindow() : Window(WindowKind::Settings) {}

SettingsWindow::~SettingsWindow() {
    DestroySilently();
    for (auto& p : pages_) p.reset();
}

bool SettingsWindow::Create(PageId initial) {
    if (!RegisterWindowClass(kClass)) return false;
    const App& app = App::Get();
    if (!keepDraft_) {
        draft_.settings = app.Config();
        draft_.autostart = autostart::IsEnabled();
        draft_.follow = app.Modes().Current() == Mode::Scheduled;
    }
    keepDraft_ = false;
    shown_ = false;
    const WindowPos saved = app.Config().settingsPos;

    const POINT pt = InitialPoint(&saved);
    wchar_t title[128];
    i18n::StripMnemonic(i18n::Tr(S::SetTitle), title, 128);
    if (!CreateTopLevel(kClass, title, WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN, WS_EX_CONTROLPARENT, pt)) return false;
    fonts_.Create(::GetDpiForWindow(hwnd_));
    // A page that could not be created would be shown empty: fail instead, so that App drops this window (the
    // destructor destroys it) and the next attempt starts afresh.
    if (!CreateControls()) return false;
    ComputeMinimumSize();
    if (saved.valid && saved.w > 0 && saved.h > 0) {
        ::SetWindowPos(hwnd_, nullptr, saved.x, saved.y, saved.w, saved.h, SWP_NOZORDER | SWP_NOACTIVATE);
    } else {
        const UINT dpi = ::GetDpiForWindow(hwnd_);
        SetClientSize(Max(minClientW_, ui::Scale(980, dpi)), Max(minClientH_, ui::Scale(660, dpi)));
    }
    // A saved size may come from another DPI or a language with shorter texts: never open below the minimum.
    RECT rc{};
    ::GetClientRect(hwnd_, &rc);
    if (rc.right < minClientW_ || rc.bottom < minClientH_)
        SetClientSize(Max(rc.right, minClientW_), Max(rc.bottom, minClientH_));
    Layout();
    FitToWorkArea(!saved.valid, &saved);
    SelectPage(initial);
    shown_ = true;
    ::ShowWindow(hwnd_, SW_SHOW);
    ::SetForegroundWindow(hwnd_);
    ::SetFocus(nav_[static_cast<int>(current_)]);
    return true;
}

bool SettingsWindow::CreateControls() {
    for (int i = 0; i < kPageCount; ++i) {
        nav_[i] = ui::Child(hwnd_, L"BUTTON", i18n::Tr(kNav[i].label),
                            BS_AUTORADIOBUTTON | (i == 0 ? WS_GROUP | WS_TABSTOP : 0), kIdNavFirst + i);
        ui::MakeCustom(nav_[i], ui::CustomKind::Nav, kNav[i].glyph, fonts_.icons.Get());
    }
    pages_[0] = std::make_unique<GeneralPage>(draft_, fonts_);
    pages_[1] = std::make_unique<KeepAwakePage>(draft_, fonts_);
    pages_[2] = std::make_unique<PausePage>(draft_, fonts_);
    pages_[3] = std::make_unique<DurationsPage>(draft_, fonts_);
    pages_[4] = std::make_unique<SchedulePage>(draft_, fonts_);
    for (auto& p : pages_) {
        if (!p->Create(hwnd_)) return false;
        p->Load();
    }
    status_ = ui::Child(hwnd_, L"STATIC", L"", SS_LEFT | SS_NOPREFIX, ui::kIdErrorFirst);
    btnSave_ = ui::Child(hwnd_, L"BUTTON", i18n::Tr(S::BtnSave), BS_DEFPUSHBUTTON | WS_TABSTOP | WS_GROUP, IDOK);
    btnCancel_ = ui::Child(hwnd_, L"BUTTON", i18n::Tr(S::BtnCancel), BS_PUSHBUTTON | WS_TABSTOP, IDCANCEL);
    OnFontsChanged();
    ApplyTheme();
    return true;
}

void SettingsWindow::OnFontsChanged() {
    for (HWND n : nav_) {
        ::SendMessageW(n, WM_SETFONT, reinterpret_cast<WPARAM>(fonts_.normal.Get()), FALSE);
        ui::SetIconFont(n, fonts_.icons.Get());
    }
    for (HWND h : {status_, btnSave_, btnCancel_})
        ::SendMessageW(h, WM_SETFONT, reinterpret_cast<WPARAM>(fonts_.normal.Get()), FALSE);
    for (auto& p : pages_)
        if (p) p->OnFontsChanged();
}

void SettingsWindow::Layout() {
    if (!hwnd_ || !pages_[0] || !btnCancel_) return;  // WM_SIZE arrives while the window is still being built
    const UINT dpi = ::GetDpiForWindow(hwnd_);
    auto S_ = [dpi](int v) { return ui::Scale(v, dpi); };
    HFONT font = fonts_.normal.Get();
    RECT rc{};
    ::GetClientRect(hwnd_, &rc);
    const int W = rc.right, H = rc.bottom;

    // Navigation.
    int navW = S_(180);
    for (HWND n : nav_) navW = Max(navW, ui::CustomSize(n, ui::CustomKind::Nav, font, dpi, 0).cx);
    if (navW > S_(280)) navW = S_(280);
    const int navX = S_(8), itemH = S_(38);
    int y = S_(16);
    for (HWND n : nav_) {
        ui::Place(n, navX, y, navW, itemH);
        y += itemH + S_(2);
    }

    // Footer.
    const SIZE sv = ui::MeasureWindowText(font, btnSave_, 0), cn = ui::MeasureWindowText(font, btnCancel_, 0);
    const int bw = Max(Max(sv.cx, cn.cx) + S_(32), S_(110));
    const int bh = Max(sv.cy + S_(14), S_(32));
    const int footerH = S_(14) + bh + S_(18);

    // Pages.
    const int contentX = navX + navW + S_(8);
    const int contentW = Max(W - contentX, S_(200));
    const int pageH = Max(H - footerH, S_(100));

    for (auto& p : pages_) {
        ui::Place(p->Hwnd(), contentX, 0, contentW, pageH);
        p->Layout(contentW, pageH);
    }

    const int by = H - S_(18) - bh;
    ui::Place(btnCancel_, W - S_(24) - bw, by, bw, bh);
    ui::Place(btnSave_, W - S_(24) - 2 * bw - S_(8), by, bw, bh);
    const int statusX = contentX + S_(24);
    const int statusW = Max(W - S_(24) - 2 * bw - S_(8) - S_(16) - statusX, S_(40));
    const SIZE st = ui::MeasureWindowText(font, status_, statusW);
    ui::Place(status_, statusX, by + (bh - st.cy) / 2, statusW, st.cy);
    ::InvalidateRect(hwnd_, nullptr, TRUE);
}

void SettingsWindow::ComputeMinimumSize() {
    if (!hwnd_ || !pages_[0] || !btnCancel_) return;
    const UINT dpi = ::GetDpiForWindow(hwnd_);
    auto S_ = [dpi](int v) { return ui::Scale(v, dpi); };
    HFONT font = fonts_.normal.Get();
    int navW = S_(180);
    for (HWND n : nav_) navW = Max(navW, ui::CustomSize(n, ui::CustomKind::Nav, font, dpi, 0).cx);
    if (navW > S_(280)) navW = S_(280);
    const int navBottom = S_(16) + kPageCount * (S_(38) + S_(2)) + S_(16);
    const SIZE sv = ui::MeasureWindowText(font, btnSave_, 0);
    const int bh = Max(sv.cy + S_(14), S_(32));
    const int footerH = S_(14) + bh + S_(18);
    const int contentX = S_(8) + navW + S_(8);
    // The tallest page at the narrowest content width (where text wraps the most). This lays the pages out at
    // that width, so the caller runs Layout() afterwards.
    const int minContentW = S_(600);
    int minPageH = 0;
    for (auto& p : pages_) minPageH = Max(minPageH, p->Layout(minContentW, 0));
    minClientW_ = contentX + minContentW;
    minClientH_ = Max(minPageH, navBottom) + footerH;
}

void SettingsWindow::SelectPage(PageId page, bool focusNav) {
    current_ = page;
    const int sel = static_cast<int>(page);
    for (int i = 0; i < kPageCount; ++i) {
        ::SendMessageW(nav_[i], BM_SETCHECK, i == sel ? BST_CHECKED : BST_UNCHECKED, 0);
        if (pages_[i]) ::ShowWindow(pages_[i]->Hwnd(), i == sel ? SW_SHOWNA : SW_HIDE);
    }
    if (pages_[sel]) pages_[sel]->OnShow();
    if (focusNav) ::SetFocus(nav_[sel]);
}

bool SettingsWindow::PreTranslate(MSG& msg) {
    if (msg.message != WM_KEYDOWN || ::GetKeyState(VK_CONTROL) >= 0) return false;
    int step = 0;
    if (msg.wParam == VK_TAB) step = ::GetKeyState(VK_SHIFT) < 0 ? -1 : 1;
    else if (msg.wParam == VK_NEXT) step = 1;
    else if (msg.wParam == VK_PRIOR) step = -1;
    if (!step) return false;
    // Ctrl+Tab / Ctrl+Shift+Tab / Ctrl+PgDn / Ctrl+PgUp switch tabs, like a property sheet.
    const int next = (static_cast<int>(current_) + step + kPageCount) % kPageCount;
    SelectPage(static_cast<PageId>(next), true);
    return true;
}

void SettingsWindow::OnSave() {
    // Validate every page; show the first page with a problem and put the cursor on it.
    int firstBad = -1;
    HWND badCtl = nullptr;
    for (int i = 0; i < kPageCount; ++i) {
        HWND invalid = nullptr;
        if (!pages_[i]->Store(invalid) && firstBad < 0) {
            firstBad = i;
            badCtl = invalid;
        }
    }
    if (firstBad >= 0) {
        SelectPage(static_cast<PageId>(firstBad));
        if (badCtl) {
            ::SetFocus(badCtl);
            ::SendMessageW(badCtl, EM_SETSEL, 0, -1);
        }
        ::MessageBeep(MB_ICONWARNING);
        return;
    }
    if (!App::Get().ApplySettings(draft_)) {
        ::SetWindowTextW(status_, i18n::Tr(S::SetSaveFailed));
        Layout();
        return;
    }
    ::DestroyWindow(hwnd_);
}

void SettingsWindow::SavePosition() {
    RECT r{};
    if (!::IsIconic(hwnd_) && !::IsZoomed(hwnd_)) {
        if (!::GetWindowRect(hwnd_, &r)) return;
    } else {
        // Minimised or maximised: save the restored rectangle, so the window reopens at a usable size.
        // rcNormalPosition is in workspace coordinates (relative to the work area): convert it to screen coordinates.
        WINDOWPLACEMENT wp{};
        wp.length = sizeof(wp);
        if (!::GetWindowPlacement(hwnd_, &wp)) return;
        r = wp.rcNormalPosition;
        MONITORINFO mi{};
        mi.cbSize = sizeof(mi);
        if (::GetMonitorInfoW(::MonitorFromRect(&r, MONITOR_DEFAULTTONEAREST), &mi))
            ::OffsetRect(&r, mi.rcWork.left - mi.rcMonitor.left, mi.rcWork.top - mi.rcMonitor.top);
    }
    App::Get().SaveWindowPos(WindowKind::Settings, {r.left, r.top, r.right - r.left, r.bottom - r.top, true});
}

void SettingsWindow::OnModeChanged() {
    if (hwnd_ && pages_[static_cast<int>(PageId::Schedule)])
        pages_[static_cast<int>(PageId::Schedule)]->OnModeChanged();
}

void SettingsWindow::ApplyTheme() {
    theme::ApplyToWindow(hwnd_);
    for (HWND h : {btnSave_, btnCancel_}) theme::ApplyToControl(h, theme::Control::Button);
    for (auto& p : pages_)
        if (p) p->ApplyTheme();
    ::RedrawWindow(hwnd_, nullptr, nullptr, RDW_INVALIDATE | RDW_ERASE | RDW_ALLCHILDREN | RDW_FRAME);
}

void SettingsWindow::Relocalize() {
    // Keep the unsaved edits: read every page into the draft (validity does not matter here).
    for (auto& p : pages_) {
        HWND ignored = nullptr;
        if (p) p->Store(ignored);
    }
    const PageId page = current_;
    SavePosition();
    keepDraft_ = true;
    DestroySilently();
    for (auto& p : pages_) p.reset();
    Create(page);
}

LRESULT SettingsWindow::OnMessage(UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_COMMAND: {
        const int id = LOWORD(wp), code = HIWORD(wp);
        HWND ctl = reinterpret_cast<HWND>(lp);
        if (ctl && ::GetParent(ctl) != hwnd_) {
            // IsDialogMessage sends Enter on a focused button to the root window: hand it to the button's page.
            ::SendMessageW(::GetParent(ctl), WM_COMMAND, wp, lp);
            return 0;
        }
        if (id == IDOK) OnSave();
        else if (id == IDCANCEL) ::DestroyWindow(hwnd_);
        else if (id >= kIdNavFirst && id < kIdNavFirst + kPageCount && code == BN_CLICKED)
            SelectPage(static_cast<PageId>(id - kIdNavFirst));
        return 0;
    }
    case WM_CTLCOLORSTATIC:
    case WM_CTLCOLORBTN: {
        HWND ctl = reinterpret_cast<HWND>(lp);
        HDC dc = reinterpret_cast<HDC>(wp);
        if (ctl == status_) return reinterpret_cast<LRESULT>(ui::CtlColorStatic(dc, ctl));
        ::SetBkColor(dc, theme::Colors().window);
        return reinterpret_cast<LRESULT>(theme::WindowBrush());
    }
    case WM_ERASEBKGND: return 1;
    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC dc = ::BeginPaint(hwnd_, &ps);
        ::FillRect(dc, &ps.rcPaint, theme::WindowBrush());
        ::EndPaint(hwnd_, &ps);
        return 0;
    }
    case WM_SIZE:
        if (wp != SIZE_MINIMIZED) Layout();
        return 0;
    case WM_GETMINMAXINFO: {
        if (!hwnd_ || minClientW_ == 0) break;
        RECT r{0, 0, minClientW_, minClientH_};
        ::AdjustWindowRectExForDpi(&r, static_cast<DWORD>(::GetWindowLongPtrW(hwnd_, GWL_STYLE)), FALSE,
                                   static_cast<DWORD>(::GetWindowLongPtrW(hwnd_, GWL_EXSTYLE)),
                                   ::GetDpiForWindow(hwnd_));
        reinterpret_cast<MINMAXINFO*>(lp)->ptMinTrackSize = {r.right - r.left, r.bottom - r.top};
        return 0;
    }
    case WM_DPICHANGED: {
        fonts_.Create(HIWORD(wp));
        OnFontsChanged();
        ComputeMinimumSize();
        const RECT* r = reinterpret_cast<const RECT*>(lp);
        ::SetWindowPos(hwnd_, nullptr, r->left, r->top, r->right - r->left, r->bottom - r->top,
                       SWP_NOZORDER | SWP_NOACTIVATE);
        Layout();
        return 0;
    }
    case WM_SETTINGCHANGE:
        if (wp == SPI_SETNONCLIENTMETRICS) {
            fonts_.Create(::GetDpiForWindow(hwnd_));
            OnFontsChanged();
            ComputeMinimumSize();
            Layout();
        }
        break;
    case WM_CLOSE: ::DestroyWindow(hwnd_); return 0;
    case WM_DESTROY:
        if (shown_) SavePosition();  // not for a window that failed to open
        return 0;
    default: break;
    }
    return hwnd_ ? ::DefWindowProcW(hwnd_, msg, wp, lp) : 0;
}
