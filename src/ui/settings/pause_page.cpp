// Settings > Pause: pause while locked, only when plugged in.
// (C) 2026 Salvatore Meschini. MIT License.
#include "app/app.h"
#include "ui/controls.h"
#include "ui/settings/pages.h"

namespace {
enum : int { kIdLocked = 1001, kIdAc };
}

bool PausePage::Build() {
    lblLocked_ = AddTitle(S::SetPauseLocked, 0xE72E);  // padlock
    descLocked_ = AddDesc(S::SetPauseLockedDesc);
    chkLocked_ = AddToggle(S::SetPauseLocked, kIdLocked);
    lblAc_ = AddTitle(S::SetOnlyAc, 0xE83E);  // charging battery
    const bool battery = App::Get().HasBattery();
    descAc_ = AddDesc(battery ? S::SetOnlyAcDesc : S::SetOnlyAcNoBattery);
    chkAc_ = AddToggle(S::SetOnlyAc, kIdAc);
    // On a PC without a battery the option is shown disabled, with a note explaining why.
    ::EnableWindow(chkAc_, battery);
    SetTitleDimmed(lblAc_, !battery);
    return true;
}

void PausePage::Load() {
    ::SendMessageW(chkLocked_, BM_SETCHECK, draft_.settings.pauseWhenLocked ? BST_CHECKED : BST_UNCHECKED, 0);
    ::SendMessageW(chkAc_, BM_SETCHECK, draft_.settings.onlyOnAc ? BST_CHECKED : BST_UNCHECKED, 0);
}

bool PausePage::Store(HWND& invalid) {
    (void)invalid;
    draft_.settings.pauseWhenLocked = ::SendMessageW(chkLocked_, BM_GETCHECK, 0, 0) == BST_CHECKED;
    draft_.settings.onlyOnAc = ::SendMessageW(chkAc_, BM_GETCHECK, 0, 0) == BST_CHECKED;
    return true;
}

void PausePage::DoLayout(ui::Stack& s, int) {
    const SIZE toggle = ui::CustomSize(chkLocked_, ui::CustomKind::Toggle, fonts_.normal.Get(), Dpi(), 0);
    s.BeginCard();
    s.Row(lblLocked_, descLocked_, nullptr, chkLocked_, toggle.cx, toggle.cy, nullptr, IconFor(lblLocked_));
    s.Row(lblAc_, descAc_, nullptr, chkAc_, toggle.cx, toggle.cy, nullptr, IconFor(lblAc_));
    s.EndCard();
}
