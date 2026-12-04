// Settings > Schedule: "Follow this schedule", the weekly planner, presets and the weekly total.
// (C) 2026 Salvatore Meschini. MIT License.
#include "app/app.h"
#include "ui/controls.h"
#include "ui/settings/pages.h"
#include "ui/theme.h"

namespace {
enum : int { kIdFollow = 1001, kIdPlanner, kIdWork, kIdAll, kIdClear };
}

bool SchedulePage::Build() {
    descPage_ = Add(L"STATIC", i18n::Tr(S::SetScheduleDesc), SS_LEFT | SS_NOPREFIX, ui::kIdWindowDescFirst);
    lblFollow_ = AddTitle(S::SchFollow, 0xEC92);  // calendar with a clock
    descFollow_ = AddDesc(S::SchFollowDesc);
    chkFollow_ = AddToggle(S::SchFollow, kIdFollow);
    hint_ = AddDesc(S::SchHint);
    if (!planner_.Create(hwnd_, kIdPlanner, &draft_.settings.week)) return false;
    const schedule::DayMask workDays = EffectiveWorkDays(draft_.settings);
    planner_.SetWorkDays(workDays);
    wchar_t work[256];
    planner_.WorkWeekLabel(workDays, work, std::size(work));
    btnWork_ = Add(L"BUTTON", work, BS_PUSHBUTTON | WS_TABSTOP | WS_GROUP, kIdWork);
    btnAll_ = Add(L"BUTTON", i18n::Tr(S::SchPresetAll), BS_PUSHBUTTON | WS_TABSTOP, kIdAll);
    btnClear_ = Add(L"BUTTON", i18n::Tr(S::SchPresetClear), BS_PUSHBUTTON | WS_TABSTOP, kIdClear);
    summary_ = Add(L"STATIC", L"", SS_RIGHT | SS_NOPREFIX, ui::kIdCardDescFirst + 900);
    return true;
}

void SchedulePage::Load() {
    ::SendMessageW(chkFollow_, BM_SETCHECK, draft_.follow ? BST_CHECKED : BST_UNCHECKED, 0);
    followTouched_ = false;
    planner_.Refresh();
    UpdateSummary();
}

bool SchedulePage::Store(HWND& invalid) {
    (void)invalid;
    draft_.follow = ::SendMessageW(chkFollow_, BM_GETCHECK, 0, 0) == BST_CHECKED;
    return true;  // the planner edits draft_.settings.week directly
}

void SchedulePage::OnModeChanged() {
    // Keep the toggle in step with the tray menu unless the user already changed it here.
    if (followTouched_) return;
    draft_.follow = App::Get().Modes().Current() == Mode::Scheduled;
    ::SendMessageW(chkFollow_, BM_SETCHECK, draft_.follow ? BST_CHECKED : BST_UNCHECKED, 0);
}

void SchedulePage::ApplyTheme() {
    Page::ApplyTheme();
    planner_.OnThemeChanged();
}

void SchedulePage::UpdateSummary() {
    const int slots = schedule::ActiveSlotCount(draft_.settings.week);
    WBuf<32> hours;
    hours.AppendUInt(static_cast<uint64_t>(slots / 2));
    if (slots % 2) {
        wchar_t dec[8] = L".";
        if (!::GetLocaleInfoEx(i18n::Current().locale, LOCALE_SDECIMAL, dec, 8))
            ::GetLocaleInfoEx(LOCALE_NAME_USER_DEFAULT, LOCALE_SDECIMAL, dec, 8);
        hours.Append(dec).Append(L'5');
    }
    WBuf<160> text;
    i18n::FmtId(text, S::SchSummary, hours.view());
    ::SetWindowTextW(summary_, text.c_str());
}

void SchedulePage::OnCommand(int id, int code, HWND) {
    if (id == kIdFollow && code == BN_CLICKED) {
        followTouched_ = true;
    } else if (id == kIdPlanner && code == Planner::kChanged) {
        UpdateSummary();
    } else if ((id == kIdWork || id == kIdAll || id == kIdClear) && code == BN_CLICKED) {
        draft_.settings.week = id == kIdWork  ? schedule::DefaultWeek(EffectiveWorkDays(draft_.settings))
                               : id == kIdAll ? schedule::AllWeek()
                                              : schedule::WeekMask{};
        planner_.Refresh();
        UpdateSummary();
    }
}

void SchedulePage::DoLayout(ui::Stack& s, int height) {
    HFONT font = fonts_.normal.Get();
    s.Text(descPage_, font, 12);
    const SIZE toggle = ui::CustomSize(chkFollow_, ui::CustomKind::Toggle, font, Dpi(), 0);
    s.BeginCard();
    s.Row(lblFollow_, descFollow_, nullptr, chkFollow_, toggle.cx, toggle.cy, nullptr, IconFor(lblFollow_));
    s.EndCard();

    // The planner card fills the remaining height: hint, grid, then presets and the weekly total.
    s.BeginCard();
    s.Full(hint_, ui::MeasureWindowText(font, hint_, s.InnerWidth()).cy, 8);
    int bh = S_(32);
    int bw[3] = {};
    int i = 0;
    for (HWND b : {btnWork_, btnAll_, btnClear_}) {
        const SIZE t = ui::MeasureWindowText(font, b, 0);
        bw[i++] = t.cx + S_(28);
        if (t.cy + S_(14) > bh) bh = t.cy + S_(14);
    }
    plannerMinHeight_ = S_(24 + 7 * 22);
    const int bottomPart = S_(12) + bh + S_(12) + S_(16) + S_(8);  // gap, buttons, card padding, margin
    int plannerH = height - s.Y() - bottomPart;
    if (plannerH < plannerMinHeight_) plannerH = plannerMinHeight_;
    s.Full(planner_.Hwnd(), plannerH, 12);
    int x = s.InnerLeft();
    for (int k = 0; k < 3; ++k) {
        HWND b = k == 0 ? btnWork_ : k == 1 ? btnAll_ : btnClear_;
        ui::Place(b, x, s.Y(), bw[k], bh);
        x += bw[k] + S_(8);
    }
    const int sumW = s.InnerLeft() + s.InnerWidth() - x;
    const SIZE st = ui::MeasureWindowText(font, summary_, 0);
    if (sumW >= st.cx) {
        ui::Place(summary_, x, s.Y() + (bh - st.cy) / 2, sumW, st.cy);
        s.Advance(bh);
    } else {
        // Long translations: the total goes on its own line under the buttons.
        s.Advance(bh + S_(8));
        ui::Place(summary_, s.InnerLeft(), s.Y(), s.InnerWidth(), st.cy);
        s.Advance(st.cy);
    }
    s.EndCard();
}

int SchedulePage::ReserveHeight() const { return 0; }
