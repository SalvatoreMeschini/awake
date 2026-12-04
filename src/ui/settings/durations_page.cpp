// Settings > Durations: the choices of the "Active for" and "Inactive for" menus.
//
// Each duration is one row:   [ 1 ⇅] h   [30 ⇅] min   [bin]
// "Add a duration" appends a row with a free value and puts the cursor in it; the bin removes its row; "Restore
// defaults" brings back the original list. Minutes of 60 or more are carried into the hours when a field loses
// focus. The list is sorted and duplicates are merged when the settings are saved.
// (C) 2026 Salvatore Meschini. MIT License.
#include "ui/controls.h"
#include "ui/settings/pages.h"
#include "ui/theme.h"

#include <commctrl.h>

namespace {

enum : int { kIdAdd = 1001, kIdReset, kIdRowFirst = 1100 };
constexpr UINT kMsgRemoveRow = WM_APP + 10;
constexpr int kIdStride = 8;
enum Field : int { kHours = 0, kHoursSpin, kHoursUnit, kMinutes, kMinutesSpin, kMinutesUnit, kRemove };

constexpr wchar_t kGlyphDelete = 0xE74D;  // Segoe Fluent Icons / MDL2 Assets "Delete" (bin)

int RowId(size_t row, Field f) { return kIdRowFirst + static_cast<int>(row) * kIdStride + f; }

uint32_t ReadNumber(HWND edit) {
    wchar_t buf[8];
    ::GetWindowTextW(edit, buf, 8);
    uint32_t v = 0;
    if (!ParseUInt(Trim(buf), 9999, v)) v = 0;
    return v;
}

void SetNumber(HWND edit, uint32_t v, int minDigits) {
    WBuf<8> b;
    b.AppendUInt(v, static_cast<size_t>(minDigits));
    ::SetWindowTextW(edit, b.c_str());
}

}  // namespace

bool DurationsPage::Build() {
    desc_ = Add(L"STATIC", i18n::Tr(S::DurDesc), SS_LEFT | SS_NOPREFIX, ui::kIdWindowDescFirst);
    const DWORD spinStyle = UDS_SETBUDDYINT | UDS_ALIGNRIGHT | UDS_ARROWKEYS | UDS_NOTHOUSANDS | UDS_HOTTRACK;
    for (size_t i = 0; i < durations::kMaxCount; ++i) {
        Row& r = rows_[i];
        r.hours = Add(L"EDIT", L"", ES_CENTER | ES_NUMBER | WS_TABSTOP | WS_GROUP, RowId(i, kHours), WS_EX_CLIENTEDGE);
        r.hoursSpin = Add(UPDOWN_CLASSW, L"", spinStyle, RowId(i, kHoursSpin));
        r.hoursUnit = Add(L"STATIC", i18n::Tr(S::UnitHours), SS_LEFT | SS_NOPREFIX, RowId(i, kHoursUnit));
        r.minutes = Add(L"EDIT", L"", ES_CENTER | ES_NUMBER | WS_TABSTOP, RowId(i, kMinutes), WS_EX_CLIENTEDGE);
        r.minutesSpin = Add(UPDOWN_CLASSW, L"", spinStyle, RowId(i, kMinutesSpin));
        r.minutesUnit = Add(L"STATIC", i18n::Tr(S::UnitMinutes), SS_LEFT | SS_NOPREFIX, RowId(i, kMinutesUnit));
        r.remove = Add(L"BUTTON", L"", BS_PUSHBUTTON | WS_TABSTOP, RowId(i, kRemove));
        ui::MakeCustom(r.remove, ui::CustomKind::Icon, kGlyphDelete, fonts_.icons.Get());
        ::SendMessageW(r.hours, EM_SETLIMITTEXT, 2, 0);
        ::SendMessageW(r.minutes, EM_SETLIMITTEXT, 2, 0);
        ::SendMessageW(r.hoursSpin, UDM_SETBUDDY, reinterpret_cast<WPARAM>(r.hours), 0);
        ::SendMessageW(r.hoursSpin, UDM_SETRANGE32, 0, static_cast<LPARAM>(durations::kMaxHours));
        ::SendMessageW(r.minutesSpin, UDM_SETBUDDY, reinterpret_cast<WPARAM>(r.minutes), 0);
        ::SendMessageW(r.minutesSpin, UDM_SETRANGE32, 0, 59);
        ui::AddTooltip(tip_, hwnd_, r.remove, L"", Dpi());
    }
    btnAdd_ = Add(L"BUTTON", i18n::Tr(S::DurAdd), BS_PUSHBUTTON | WS_TABSTOP | WS_GROUP, kIdAdd);
    btnReset_ = Add(L"BUTTON", i18n::Tr(S::DurReset), BS_PUSHBUTTON | WS_TABSTOP, kIdReset);
    message_ = Add(L"STATIC", L"", SS_LEFT | SS_NOPREFIX, ui::kIdCardDescFirst + 900);
    note_ = Add(L"STATIC", i18n::Tr(S::DurSorted), SS_LEFT | SS_NOPREFIX, ui::kIdWindowDescFirst + 1);
    return true;
}

void DurationsPage::OnFontsChanged() {
    Page::OnFontsChanged();
    for (const Row& r : rows_) ui::SetIconFont(r.remove, fonts_.icons.Get());
}

void DurationsPage::OnDestroy() {
    for (const Row& r : rows_) {
        ui::ClearAccessibleName(r.hours);
        ui::ClearAccessibleName(r.minutes);
    }
}

void DurationsPage::Load() {
    list_ = draft_.settings.durations;
    ShowRows();
}

void DurationsPage::SetRow(size_t i, uint32_t minutes) {
    loading_ = true;
    SetNumber(rows_[i].hours, minutes / 60, 1);
    SetNumber(rows_[i].minutes, minutes % 60, 2);
    loading_ = false;
    UpdateNames(i);
}

void DurationsPage::UpdateNames(size_t i) {
    const Row& r = rows_[i];
    const uint32_t total = ReadNumber(r.hours) * 60 + ReadNumber(r.minutes);
    wchar_t value[64];
    durations::FormatShort(total, value, std::size(value));
    WBuf<128> name;
    i18n::FmtId(name, S::DurRemove, value);
    ::SetWindowTextW(r.remove, name.c_str());  // the bin's accessible name
    TTTOOLINFOW ti{};
    ti.cbSize = sizeof(ti);
    ti.hwnd = hwnd_;
    ti.uId = reinterpret_cast<UINT_PTR>(r.remove);
    ti.lpszText = name.data();
    ::SendMessageW(tip_, TTM_UPDATETIPTEXTW, 0, reinterpret_cast<LPARAM>(&ti));

    WBuf<16> number;
    number.AppendUInt(i + 1);
    WBuf<96> field;
    i18n::FmtId(field, S::DurHours, number.view());
    ui::SetAccessibleName(r.hours, field.c_str());
    i18n::FmtId(field, S::DurMinutes, number.view());
    ui::SetAccessibleName(r.minutes, field.c_str());
}

void DurationsPage::ReadRows() {
    for (size_t i = 0; i < list_.count; ++i) {
        uint32_t total = ReadNumber(rows_[i].hours) * 60 + ReadNumber(rows_[i].minutes);
        if (total > durations::kMaxMinutes) total = durations::kMaxMinutes;
        list_.minutes[i] = static_cast<uint16_t>(total);
    }
}

void DurationsPage::ShowRows() {
    const bool removable = list_.count > 1;  // the menus need at least one duration
    for (size_t i = 0; i < durations::kMaxCount; ++i) {
        const Row& r = rows_[i];
        const bool show = i < list_.count;
        for (HWND h : {r.hours, r.hoursSpin, r.hoursUnit, r.minutes, r.minutesSpin, r.minutesUnit, r.remove})
            ::ShowWindow(h, show ? SW_SHOWNA : SW_HIDE);
        if (show) {
            SetRow(i, list_.minutes[i]);
            ::EnableWindow(r.remove, removable);
        }
    }
    const bool full = list_.count >= durations::kMaxCount;
    ::EnableWindow(btnAdd_, !full);
    ::EnableWindow(btnReset_, !durations::IsDefault(list_));
    if (full) {
        WBuf<16> max;
        max.AppendUInt(durations::kMaxCount);
        WBuf<160> text;
        i18n::FmtId(text, S::DurFull, max.view());
        SetMessage(text.c_str(), false);
    } else {
        SetMessage(L"", false);
    }
}

void DurationsPage::SetMessage(const wchar_t* text, bool error) {
    const bool hadText = ::GetWindowTextLengthW(message_) > 0;
    messageIsError_ = error;
    ::SetWindowTextW(message_, text);
    ::InvalidateRect(message_, nullptr, TRUE);
    if (hadText != (text && *text)) Relayout();
}

HBRUSH DurationsPage::OnCtlColor(HDC dc, HWND ctl) {
    if (ctl != message_ || !messageIsError_) return nullptr;
    HBRUSH br = ui::CtlColorStatic(dc, ctl);
    ::SetTextColor(dc, theme::Colors().error);
    return br;
}

bool DurationsPage::Store(HWND& invalid) {
    ReadRows();
    for (size_t i = 0; i < list_.count; ++i) {
        if (list_.minutes[i] == 0) {
            SetMessage(i18n::Tr(S::DurZero), true);
            invalid = rows_[i].hours;
            Relayout();
            return false;
        }
    }
    durations::List saved = list_;
    durations::Normalize(saved);
    draft_.settings.durations = saved;
    return true;
}

void DurationsPage::OnCommand(int id, int code, HWND) {
    if (id == kIdAdd && code == BN_CLICKED) {
        ReadRows();
        if (!durations::Append(list_, durations::Suggest(list_))) return;
        ShowRows();
        Relayout();
        HWND h = rows_[list_.count - 1].hours;
        ::SetFocus(h);
        ::SendMessageW(h, EM_SETSEL, 0, -1);
        return;
    }
    if (id == kIdReset && code == BN_CLICKED) {
        list_ = durations::Defaults();
        ShowRows();
        Relayout();
        ::SetFocus(btnAdd_);
        return;
    }
    if (id < kIdRowFirst || id >= kIdRowFirst + static_cast<int>(durations::kMaxCount) * kIdStride) return;
    const size_t row = static_cast<size_t>((id - kIdRowFirst) / kIdStride);
    const int field = (id - kIdRowFirst) % kIdStride;
    if (row >= list_.count) return;

    if (field == kRemove && code == BN_CLICKED) {
        // Later: the bin is still inside its click handler (with drawing suspended, see ui/controls.cpp), and hiding
        // it from here would not stick.
        ::PostMessageW(hwnd_, kMsgRemoveRow, row, 0);
    } else if ((field == kHours || field == kMinutes) && code == EN_CHANGE && !loading_) {
        UpdateNames(row);
        if (messageIsError_) SetMessage(L"", false);  // the user is fixing the value: drop the error
        ::EnableWindow(btnReset_, TRUE);
    } else if ((field == kHours || field == kMinutes) && code == EN_KILLFOCUS) {
        // Carry 60+ minutes into the hours ("0 h 90 min" becomes "1 h 30 min").
        const uint32_t h = ReadNumber(rows_[row].hours), m = ReadNumber(rows_[row].minutes);
        uint32_t total = h * 60 + m;
        if (total > durations::kMaxMinutes) total = durations::kMaxMinutes;
        if (m >= 60 || h > durations::kMaxHours || total != h * 60 + m) SetRow(row, total);
        else if (field == kMinutes) {
            loading_ = true;
            SetNumber(rows_[row].minutes, m, 2);  // "5" -> "05"
            loading_ = false;
        }
    }
}

LRESULT DurationsPage::OnMessage(UINT msg, WPARAM wp, LPARAM lp) {
    if (msg == kMsgRemoveRow) {
        RemoveRow(static_cast<size_t>(wp));
        return 0;
    }
    return Page::OnMessage(msg, wp, lp);
}

void DurationsPage::RemoveRow(size_t row) {
    if (row >= list_.count || list_.count <= 1) return;
    ReadRows();
    durations::RemoveAt(list_, row);
    ShowRows();
    Relayout();
    // Keep the keyboard where it was: the bin of the row that moved up, else the last one, else Add.
    if (list_.count > 1) ::SetFocus(rows_[row < list_.count ? row : list_.count - 1].remove);
    else ::SetFocus(btnAdd_);
}

void DurationsPage::DoLayout(ui::Stack& s, int) {
    HFONT font = fonts_.normal.Get();
    s.Text(desc_, font, 12);

    const int fieldW = S_(64), fieldH = FieldHeight();
    const int unitH = ui::MeasureText(font, i18n::Tr(S::UnitHours), 0).cx;
    const int unitM = ui::MeasureText(font, i18n::Tr(S::UnitMinutes), 0).cx;
    const int bin = S_(32);
    const int chipW = fieldW + S_(6) + unitH + S_(18) + fieldW + S_(6) + unitM + S_(14) + bin;
    const int colGap = S_(40);
    rowHeight_ = (fieldH > bin ? fieldH : bin) + S_(10);

    s.BeginCard();
    columns_ = s.InnerWidth() >= 2 * chipW + colGap ? 2 : 1;
    const int top = s.Y();
    for (size_t i = 0; i < list_.count; ++i) {
        const Row& r = rows_[i];
        const int col = static_cast<int>(i) % columns_, line = static_cast<int>(i) / columns_;
        int x = s.InnerLeft() + col * (chipW + colGap);
        const int y = top + line * rowHeight_;
        const int fy = y + (rowHeight_ - S_(10) - fieldH) / 2;
        const int ty = y + (rowHeight_ - S_(10) - ui::LineHeight(font)) / 2;
        ui::Place(r.hours, x, fy, fieldW, fieldH);
        ::SendMessageW(r.hoursSpin, UDM_SETBUDDY, reinterpret_cast<WPARAM>(r.hours), 0);
        x += fieldW + S_(6);
        ui::Place(r.hoursUnit, x, ty, unitH, ui::LineHeight(font));
        x += unitH + S_(18);
        ui::Place(r.minutes, x, fy, fieldW, fieldH);
        ::SendMessageW(r.minutesSpin, UDM_SETBUDDY, reinterpret_cast<WPARAM>(r.minutes), 0);
        x += fieldW + S_(6);
        ui::Place(r.minutesUnit, x, ty, unitM, ui::LineHeight(font));
        x += unitM + S_(14);
        ui::Place(r.remove, x, y + (rowHeight_ - S_(10) - bin) / 2, bin, bin);
    }
    const int lines =
        static_cast<int>((list_.count + static_cast<size_t>(columns_) - 1) / static_cast<size_t>(columns_));
    s.Advance(lines * rowHeight_ + S_(4));

    // Buttons, then the message (limit reached / invalid value).
    const SIZE a = ui::MeasureWindowText(font, btnAdd_, 0), r = ui::MeasureWindowText(font, btnReset_, 0);
    const int bh = (a.cy + S_(14)) > S_(32) ? a.cy + S_(14) : S_(32);
    const int aw = a.cx + S_(32), rw = r.cx + S_(32);
    ui::Place(btnAdd_, s.InnerLeft(), s.Y(), aw, bh);
    ui::Place(btnReset_, s.InnerLeft() + aw + S_(8), s.Y(), rw, bh);
    s.Advance(bh);
    if (::GetWindowTextLengthW(message_) > 0) {
        s.Gap(8);
        const SIZE m = ui::MeasureWindowText(font, message_, s.InnerWidth());
        ui::Place(message_, s.InnerLeft(), s.Y(), s.InnerWidth(), m.cy);
        s.Advance(m.cy);
    } else {
        ui::Place(message_, s.InnerLeft(), s.Y(), 0, 0);
    }
    s.EndCard();
    s.Text(note_, font, 0);
}

int DurationsPage::ReserveHeight() const {
    // Room for every row that can still be added, so the window's minimum size never cuts the list.
    const size_t cols = static_cast<size_t>(columns_ > 0 ? columns_ : 1);
    const size_t now = (list_.count + cols - 1) / cols, max = (durations::kMaxCount + cols - 1) / cols;
    return static_cast<int>(max - now) * rowHeight_ + ui::LineHeight(fonts_.normal.Get());
}
