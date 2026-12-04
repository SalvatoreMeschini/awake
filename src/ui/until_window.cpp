// Active until window.
// (C) 2026 Salvatore Meschini. MIT License.
#include "ui/until_window.h"

#include "app/app.h"
#include "app/status_text.h"
#include "core/i18n.h"
#include "core/schedule.h"
#include "core/until.h"
#include "ui/controls.h"
#include "ui/theme.h"

#include <commctrl.h>

namespace {

constexpr const wchar_t* kClass = L"Awake.Until";
enum : int { kIdDay = 1001, kIdTime, kIdSpin, kIdQuickEnd, kIdQuickStart };
constexpr UINT_PTR kTimerRefresh = 1;
constexpr UINT kRefreshMs = 20000;  // the "from now" time, the day list after midnight, a time that has just passed

int Max(int a, int b) { return a > b ? a : b; }

void Local(SYSTEMTIME& st) { ::GetLocalTime(&st); }

}  // namespace

UntilWindow::UntilWindow() : Window(WindowKind::Until) {}

UntilWindow::~UntilWindow() { DestroySilently(); }

bool UntilWindow::Create() {
    if (!RegisterWindowClass(kClass)) return false;
    const POINT pt = InitialPoint(nullptr);
    if (!CreateTopLevel(kClass, i18n::Tr(S::UntilTitle), WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_CLIPCHILDREN, 0,
                        pt))
        return false;
    fonts_.Create(::GetDpiForWindow(hwnd_));
    if (!::GetLocaleInfoEx(LOCALE_NAME_USER_DEFAULT, LOCALE_S1159, am_, 16)) am_[0] = 0;
    if (!::GetLocaleInfoEx(LOCALE_NAME_USER_DEFAULT, LOCALE_S2359, pm_, 16)) pm_[0] = 0;

    using ui::Child;
    HWND p = hwnd_;
    // Creation order is the tab order; each title's mnemonic moves the focus to the field after it.
    iconDay_ = ui::CreateRowIcon(p, 0xE787, &fonts_);  // calendar
    lblDay_ = Child(p, L"STATIC", i18n::Tr(S::UntilDay), SS_LEFT | WS_GROUP, ui::kIdCardTitleFirst);
    descDay_ = Child(p, L"STATIC", i18n::Tr(S::UntilDayDesc), SS_LEFT | SS_NOPREFIX, ui::kIdCardDescFirst);
    cmbDay_ = Child(p, L"COMBOBOX", L"", CBS_DROPDOWNLIST | WS_TABSTOP | WS_VSCROLL | WS_GROUP, kIdDay);
    iconTime_ = ui::CreateRowIcon(p, 0xE823, &fonts_);  // clock
    lblTime_ = Child(p, L"STATIC", i18n::Tr(S::UntilTime), SS_LEFT | WS_GROUP, ui::kIdCardTitleFirst + 1);
    descTime_ = Child(p, L"STATIC", L"", SS_LEFT | SS_NOPREFIX, ui::kIdCardDescFirst + 1);
    edtTime_ = Child(p, L"EDIT", L"", ES_LEFT | ES_AUTOHSCROLL | WS_TABSTOP | WS_GROUP, kIdTime, WS_EX_CLIENTEDGE);
    spnTime_ = Child(p, UPDOWN_CLASSW, L"", UDS_ALIGNRIGHT | UDS_ARROWKEYS | UDS_HOTTRACK, kIdSpin);
    lblQuick_ =
        Child(p, L"STATIC", i18n::Tr(S::UntilQuick), SS_LEFT | SS_NOPREFIX | WS_GROUP, ui::kIdCardDescFirst + 2);
    lnkEnd_ = Child(p, L"BUTTON", L"", BS_PUSHBUTTON | WS_TABSTOP | WS_GROUP, kIdQuickEnd);
    lnkStart_ = Child(p, L"BUTTON", L"", BS_PUSHBUTTON | WS_TABSTOP, kIdQuickStart);
    for (HWND h : {lnkEnd_, lnkStart_}) ui::MakeCustom(h, ui::CustomKind::Link);
    summary_ = Child(p, L"STATIC", L"", SS_LEFT | SS_NOPREFIX | WS_GROUP, ui::kIdWindowDescFirst);
    btnStart_ = Child(p, L"BUTTON", i18n::Tr(S::BtnStart), BS_DEFPUSHBUTTON | WS_TABSTOP | WS_GROUP, IDOK);
    btnCancel_ = Child(p, L"BUTTON", i18n::Tr(S::BtnCancel), BS_PUSHBUTTON | WS_TABSTOP, IDCANCEL);
    if (!cmbDay_ || !edtTime_ || !spnTime_ || !summary_ || !btnStart_ || !btnCancel_) return false;

    ::SendMessageW(edtTime_, EM_SETLIMITTEXT, 16, 0);
    ::SendMessageW(spnTime_, UDM_SETBUDDY, reinterpret_cast<WPARAM>(edtTime_), 0);
    // The position isn't used (UDN_DELTAPOS steps the time); a range keeps both arrows working.
    ::SendMessageW(spnTime_, UDM_SETRANGE32, 0, 100);
    ::SendMessageW(spnTime_, UDM_SETPOS32, 0, 50);
    SYSTEMTIME example{};
    Local(example);
    example.wHour = 18;
    example.wMinute = 0;
    wchar_t time[32];
    status::FormatTime(example, time, std::size(time));
    WBuf<256> desc;
    i18n::FmtId(desc, S::UntilTimeDesc, time);
    ::SetWindowTextW(descTime_, desc.c_str());

    FillDays();
    FindQuickPicks();
    SetTarget(InitialTarget());

    ui::SetFontForChildren(hwnd_, fonts_.normal.Get());
    ApplyTheme();
    Update();
    Layout();
    FitToWorkArea(true, nullptr);
    ::SetTimer(hwnd_, kTimerRefresh, kRefreshMs, nullptr);
    ::ShowWindow(hwnd_, SW_SHOW);
    ::SetForegroundWindow(hwnd_);
    ::SetFocus(edtTime_);
    ::SendMessageW(edtTime_, EM_SETSEL, 0, -1);
    return true;
}

void UntilWindow::FillDays() {
    Local(today_);
    ::SendMessageW(cmbDay_, CB_RESETCONTENT, 0, 0);
    for (int d = 0; d <= until::kDaysAhead; ++d) {
        const SYSTEMTIME day = until::DayAt(today_, d, 0);
        wchar_t name[96];
        status::FormatLongDay(day, name, std::size(name));
        WBuf<128> item;
        if (d == 0) i18n::FmtId(item, S::UntilDayToday, name);
        else if (d == 1) i18n::FmtId(item, S::UntilDayTomorrow, name);
        else item.Assign(name);
        ::SendMessageW(cmbDay_, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(item.c_str()));
    }
}

void UntilWindow::SetTarget(const SYSTEMTIME& local) {
    int day = until::DaysBetween(today_, local);
    if (day < 0) day = 0;
    if (day > until::kDaysAhead) day = until::kDaysAhead;
    ::SendMessageW(cmbDay_, CB_SETCURSEL, static_cast<WPARAM>(day), 0);
    wchar_t time[32];
    status::FormatTime(local, time, std::size(time));
    formatting_ = true;
    ::SetWindowTextW(edtTime_, time);
    formatting_ = false;
}

SYSTEMTIME UntilWindow::InitialTarget() const {
    const App& app = App::Get();
    SYSTEMTIME now{}, target{};
    Local(now);
    if (const uint64_t running = app.Modes().UntilUtc(); running && until::UtcToLocal(running, target)) return target;
    const until::Recent& recent = app.Config().recentUntil;
    if (recent.count) return until::NextOccurrence(now, recent.minutes[0]);
    // In about an hour, on a quarter hour.
    const SYSTEMTIME later = schedule::AddMinutes(now, 60);
    const int m = until::MinuteOfDay(later);
    const int rounded = (m + until::kStepMinutes - 1) / until::kStepMinutes * until::kStepMinutes;
    return until::DayAt(later, rounded / until::kMinutesPerDay, rounded % until::kMinutesPerDay);
}

void UntilWindow::FindQuickPicks() {
    // From the weekly schedule: the end of the current (or next) block of marked times, and the start of the next.
    const schedule::WeekMask& week = App::Get().Config().week;
    SYSTEMTIME now{}, first{}, second{};
    Local(now);
    hasQuickEnd_ = hasQuickStart_ = false;
    if (schedule::NextTransition(week, now, first) && schedule::NextTransition(week, first, second)) {
        const bool activeNow = schedule::IsActiveAt(week, now);
        quickEnd_ = activeNow ? first : second;
        quickStart_ = activeNow ? second : first;
        hasQuickEnd_ = until::DaysBetween(now, quickEnd_) <= until::kDaysAhead;
        hasQuickStart_ = until::DaysBetween(now, quickStart_) <= until::kDaysAhead;
    }
    auto label = [&now](HWND link, S id, const SYSTEMTIME& when, bool show) {
        wchar_t text[64];
        status::FormatDeadline(when, now, text, std::size(text));
        WBuf<160> b;
        i18n::FmtId(b, id, text);
        ::SetWindowTextW(link, b.c_str());
        ::ShowWindow(link, show ? SW_SHOWNA : SW_HIDE);
    };
    label(lnkEnd_, S::UntilQuickEnd, quickEnd_, hasQuickEnd_);
    label(lnkStart_, S::UntilQuickStart, quickStart_, hasQuickStart_);
    ::ShowWindow(lblQuick_, hasQuickEnd_ || hasQuickStart_ ? SW_SHOWNA : SW_HIDE);
}

bool UntilWindow::ReadTime(int& minuteOfDay) const {
    wchar_t text[32];
    ::GetWindowTextW(edtTime_, text, 32);
    return until::ParseTimeOfDay(text, am_, pm_, minuteOfDay);
}

bool UntilWindow::ReadTarget(SYSTEMTIME& local, int& minuteOfDay, uint64_t& utc) const {
    if (!ReadTime(minuteOfDay)) return false;
    int day = static_cast<int>(::SendMessageW(cmbDay_, CB_GETCURSEL, 0, 0));
    if (day < 0) day = 0;
    local = until::DayAt(today_, day, minuteOfDay);
    return until::LocalToUtc(local, utc) && utc > until::NowUtc();
}

void UntilWindow::Update() {
    int minute = 0;
    const bool timeOk = ReadTime(minute);
    wchar_t example[32];
    SYSTEMTIME ex{};
    Local(ex);
    ex.wHour = 18;
    ex.wMinute = 0;
    status::FormatTime(ex, example, std::size(example));
    WBuf<256> text;
    i18n::FmtId(text, timeOk ? S::UntilTimeDesc : S::UntilTimeInvalid, example);
    ::SetWindowTextW(descTime_, text.c_str());
    ui::SetError(descTime_, !timeOk);

    SYSTEMTIME local{};
    uint64_t utc = 0;
    const bool ok = timeOk && ReadTarget(local, minute, utc);
    WBuf<512> summary;
    if (ok) {
        wchar_t day[96], time[32], left[64];
        status::FormatLongDay(local, day, std::size(day));
        status::FormatTime(local, time, std::size(time));
        status::FormatRemaining((utc - until::NowUtc()) / 10000, left, std::size(left));
        i18n::FmtId(summary, S::UntilSummary, day, time, left);
    } else if (timeOk) {
        summary.Assign(i18n::Tr(S::UntilPast));
    }
    ::SetWindowTextW(summary_, summary.c_str());
    ui::SetError(summary_, timeOk && !ok);
    ::EnableWindow(btnStart_, ok);
    if (::IsWindowVisible(hwnd_)) Layout();
}

void UntilWindow::StepTime(int direction) {
    int minute = 0;
    if (!ReadTime(minute)) {
        SYSTEMTIME now{};
        Local(now);
        minute = until::MinuteOfDay(now);
    }
    minute = direction > 0 ? until::StepUp(minute) : until::StepDown(minute);
    SYSTEMTIME t = until::DayAt(today_, 0, minute);
    wchar_t time[32];
    status::FormatTime(t, time, std::size(time));
    formatting_ = true;
    ::SetWindowTextW(edtTime_, time);
    formatting_ = false;
    ::SendMessageW(edtTime_, EM_SETSEL, 0, -1);
    Update();
}

void UntilWindow::Start() {
    SYSTEMTIME local{};
    int minute = 0;
    uint64_t utc = 0;
    if (!ReadTarget(local, minute, utc) || !App::Get().StartUntil(utc, minute)) {
        Update();  // the time passed in the meantime: say so
        return;
    }
    ::DestroyWindow(hwnd_);
}

void UntilWindow::Layout() {
    const UINT dpi = ::GetDpiForWindow(hwnd_);
    auto S_ = [dpi](int v) { return ui::Scale(v, dpi); };
    HFONT font = fonts_.normal.Get();
    const int margin = S_(16);
    const int width = S_(560);
    const int fieldH = ui::LineHeight(font) + S_(12);

    int comboW = S_(200);
    const int count = static_cast<int>(::SendMessageW(cmbDay_, CB_GETCOUNT, 0, 0));
    for (int i = 0; i < count; ++i) {
        wchar_t buf[128] = L"";
        const LRESULT len = ::SendMessageW(cmbDay_, CB_GETLBTEXTLEN, static_cast<WPARAM>(i), 0);
        if (len < 0 || len >= 127) continue;
        ::SendMessageW(cmbDay_, CB_GETLBTEXT, static_cast<WPARAM>(i), reinterpret_cast<LPARAM>(buf));
        comboW = Max(comboW, ui::MeasureText(font, buf, 0).cx + S_(48));
    }
    if (comboW > S_(300)) comboW = S_(300);
    SYSTEMTIME sample{};
    Local(sample);
    sample.wHour = 23;
    sample.wMinute = 45;
    wchar_t time[32];
    status::FormatTime(sample, time, std::size(time));
    const int timeW = Max(ui::MeasureText(font, time, 0).cx + S_(48), S_(110));

    ui::Stack s(font, dpi, margin, width, margin);
    s.BeginCard();
    s.Row(lblDay_, descDay_, nullptr, cmbDay_, comboW, fieldH, nullptr, iconDay_);
    s.Row(lblTime_, descTime_, nullptr, edtTime_, timeW, fieldH, spnTime_, iconTime_);
    s.EndCard();
    // The list shows ten days at a time; the rest scroll.
    ::SendMessageW(cmbDay_, CB_SETMINVISIBLE, 10, 0);

    if (hasQuickEnd_ || hasQuickStart_) {
        s.Gap(8);
        s.BeginCard();
        s.Full(lblQuick_, ui::MeasureWindowText(font, lblQuick_, s.InnerWidth()).cy, 6);
        for (HWND link : {lnkEnd_, lnkStart_}) {
            if (!(::GetWindowLongPtrW(link, GWL_STYLE) & WS_VISIBLE)) continue;
            const SIZE sz = ui::CustomSize(link, ui::CustomKind::Link, font, dpi, s.InnerWidth());
            const int y = s.Y();
            s.Full(link, sz.cy, 2);
            ui::Place(link, s.InnerLeft(), y, sz.cx, sz.cy);  // only as wide as its text
        }
        s.EndCard();
    }
    s.Gap(12);
    const int summaryY = s.Y();
    summaryH_ = Max(summaryH_, ui::MeasureWindowText(font, summary_, width).cy);
    summaryH_ = Max(summaryH_, 2 * ui::LineHeight(font));
    ui::Place(summary_, margin, summaryY, width, summaryH_);
    int y = summaryY + summaryH_ + S_(16);

    const SIZE c1 = ui::MeasureWindowText(font, btnStart_, 0), c2 = ui::MeasureWindowText(font, btnCancel_, 0);
    const int bw = Max(Max(c1.cx, c2.cx) + S_(32), S_(100));
    const int bh = Max(c1.cy + S_(14), S_(32));
    const int clientW = width + 2 * margin;
    ui::Place(btnCancel_, clientW - margin - bw, y, bw, bh);
    ui::Place(btnStart_, clientW - margin - 2 * bw - S_(8), y, bw, bh);
    y += bh + margin;

    cardCount_ = s.CardCount() < 2 ? s.CardCount() : 2;
    for (int i = 0; i < cardCount_; ++i) cards_[i] = s.Cards()[i];
    SetClientSize(clientW, y);
    ::InvalidateRect(hwnd_, nullptr, TRUE);
}

void UntilWindow::ApplyTheme() {
    theme::ApplyToWindow(hwnd_);
    theme::ApplyToControl(cmbDay_, theme::Control::Combo);
    theme::ApplyToControl(edtTime_, theme::Control::Edit);
    theme::ApplyToControl(spnTime_, theme::Control::Spin);
    for (HWND h : {btnStart_, btnCancel_}) theme::ApplyToControl(h, theme::Control::Button);
    ::RedrawWindow(hwnd_, nullptr, nullptr, RDW_INVALIDATE | RDW_ERASE | RDW_ALLCHILDREN | RDW_FRAME);
}

void UntilWindow::Relocalize() {
    DestroySilently();
    summaryH_ = 0;
    Create();
}

LRESULT UntilWindow::OnMessage(UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_COMMAND: {
        const int id = LOWORD(wp), code = HIWORD(wp);
        if (id == IDCANCEL) ::DestroyWindow(hwnd_);
        else if (id == IDOK) Start();
        else if (id == kIdDay && code == CBN_SELCHANGE) Update();
        else if (id == kIdTime && code == EN_CHANGE && !formatting_) Update();
        else if (id == kIdTime && code == EN_KILLFOCUS) {
            // Rewrite a valid time in the Windows format ("1800" becomes "18:00").
            int minute = 0;
            if (ReadTime(minute)) {
                wchar_t time[32];
                status::FormatTime(until::DayAt(today_, 0, minute), time, std::size(time));
                formatting_ = true;
                ::SetWindowTextW(edtTime_, time);
                formatting_ = false;
            }
        } else if ((id == kIdQuickEnd || id == kIdQuickStart) && code == BN_CLICKED) {
            SetTarget(id == kIdQuickEnd ? quickEnd_ : quickStart_);
            Update();
            ::SetFocus(btnStart_);
        }
        return 0;
    }
    case WM_NOTIFY: {
        const auto* nm = reinterpret_cast<const NMUPDOWN*>(lp);
        if (nm->hdr.hwndFrom == spnTime_ && nm->hdr.code == UDN_DELTAPOS) {
            StepTime(nm->iDelta);
            return TRUE;  // the position itself doesn't change
        }
        break;
    }
    case WM_TIMER:
        if (wp == kTimerRefresh) {
            SYSTEMTIME now{};
            Local(now);
            if (now.wDay != today_.wDay || now.wMonth != today_.wMonth || now.wYear != today_.wYear) {
                // After midnight the list starts from the new today; keep the same date selected (the time field
                // is left as typed).
                const int old = static_cast<int>(::SendMessageW(cmbDay_, CB_GETCURSEL, 0, 0));
                const SYSTEMTIME date = until::DayAt(today_, old < 0 ? 0 : old, 0);
                FillDays();
                int day = until::DaysBetween(today_, date);
                if (day < 0) day = 0;
                if (day > until::kDaysAhead) day = until::kDaysAhead;
                ::SendMessageW(cmbDay_, CB_SETCURSEL, static_cast<WPARAM>(day), 0);
            }
            FindQuickPicks();
            Update();
        }
        return 0;
    case WM_CTLCOLORSTATIC:
    case WM_CTLCOLORBTN: {
        HWND ctl = reinterpret_cast<HWND>(lp);
        HDC dc = reinterpret_cast<HDC>(wp);
        if (ctl == btnStart_ || ctl == btnCancel_) {
            ::SetBkColor(dc, theme::Colors().window);
            return reinterpret_cast<LRESULT>(theme::WindowBrush());
        }
        return reinterpret_cast<LRESULT>(ui::CtlColorStatic(dc, ctl));
    }
    case WM_CTLCOLOREDIT:
    case WM_CTLCOLORLISTBOX: return reinterpret_cast<LRESULT>(ui::CtlColorEdit(reinterpret_cast<HDC>(wp)));
    case WM_ERASEBKGND: return 1;
    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC dc = ::BeginPaint(hwnd_, &ps);
        RECT rc;
        ::GetClientRect(hwnd_, &rc);
        ui::PaintBackground(dc, rc, cards_, cardCount_, ::GetDpiForWindow(hwnd_));
        ::EndPaint(hwnd_, &ps);
        return 0;
    }
    case WM_DPICHANGED: {
        fonts_.Create(HIWORD(wp));
        ui::SetFontForChildren(hwnd_, fonts_.normal.Get());
        summaryH_ = 0;
        const RECT* r = reinterpret_cast<const RECT*>(lp);
        ::SetWindowPos(hwnd_, nullptr, r->left, r->top, r->right - r->left, r->bottom - r->top,
                       SWP_NOZORDER | SWP_NOACTIVATE);
        Layout();
        return 0;
    }
    case WM_DESTROY: ::KillTimer(hwnd_, kTimerRefresh); return 0;
    case WM_CLOSE: ::DestroyWindow(hwnd_); return 0;
    default: break;
    }
    return ::DefWindowProcW(hwnd_, msg, wp, lp);
}
