// Settings > General: language, theme, start with Windows, show all notification area icons.
// (C) 2026 Salvatore Meschini. MIT License.
#include "app/app.h"
#include "system/autostart.h"
#include "system/tray_promote.h"
#include "ui/controls.h"
#include "ui/settings/pages.h"

namespace {

enum : int { kIdLang = 1001, kIdTheme, kIdAuto, kIdIcons };

int ComboWidth(HWND h, HFONT font, UINT dpi) {
    int w = 0;
    const int n = static_cast<int>(::SendMessageW(h, CB_GETCOUNT, 0, 0));
    for (int i = 0; i < n; ++i) {
        wchar_t buf[128];
        if (::SendMessageW(h, CB_GETLBTEXTLEN, static_cast<WPARAM>(i), 0) >= 127) continue;
        ::SendMessageW(h, CB_GETLBTEXT, static_cast<WPARAM>(i), reinterpret_cast<LPARAM>(buf));
        const int tw = ui::MeasureText(font, buf, 0).cx;
        if (tw > w) w = tw;
    }
    w += ui::Scale(48, dpi);  // padding and the drop-down arrow
    if (w < ui::Scale(180, dpi)) w = ui::Scale(180, dpi);
    if (w > ui::Scale(300, dpi)) w = ui::Scale(300, dpi);
    return w;
}

}  // namespace

bool GeneralPage::Build() {
    const DWORD kCombo = CBS_DROPDOWNLIST | WS_TABSTOP | WS_VSCROLL | WS_GROUP;
    lblLang_ = AddTitle(S::SetLanguage, 0xF2B7);  // globe with characters
    descLang_ = AddDesc(S::SetLanguageDesc);
    cmbLang_ = Add(L"COMBOBOX", L"", kCombo, kIdLang);
    lblTheme_ = AddTitle(S::SetTheme, 0xE793);  // half-filled sun: light and dark
    descTheme_ = AddDesc(S::SetThemeDesc);
    cmbTheme_ = Add(L"COMBOBOX", L"", kCombo, kIdTheme);
    lblAuto_ = AddTitle(S::SetAutostart, 0xE77B);  // person: when I sign in
    descAuto_ = AddDesc(S::SetAutostartDesc);
    hintAuto_ = Add(L"STATIC", i18n::Tr(S::SetAutostartDisabled), SS_LEFT | SS_NOPREFIX, ui::kIdCardErrorFirst);
    chkAuto_ = AddToggle(S::SetAutostart, kIdAuto);
    lblIcons_ = AddTitle(S::SetTrayIcons, 0xE890);  // eye: always visible
    descIcons_ = AddDesc(S::SetTrayIconsDesc);
    msgIcons_ = Add(L"STATIC", L"", SS_LEFT | SS_NOPREFIX, ui::kIdCardDescFirst + 900);
    ::ShowWindow(msgIcons_, SW_HIDE);  // until the button is used
    btnIcons_ = Add(L"BUTTON", i18n::Tr(S::SetTrayIconsShow), BS_PUSHBUTTON | WS_TABSTOP | WS_GROUP, kIdIcons);
    iconsSupported_ = traypromote::IsSupported();
    if (!iconsSupported_) {
        for (HWND h : {lblIcons_, IconFor(lblIcons_), descIcons_, btnIcons_})
            if (h) ::ShowWindow(h, SW_HIDE);
    }

    langCount_ = i18n::Discover(App::Get().LanguagesDir(), langs_, i18n::kMaxLanguages);
    for (int i = 0; i < langCount_; ++i)
        ::SendMessageW(cmbLang_, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(langs_[i].name));
    for (S t : {S::ThemeSystem, S::ThemeLight, S::ThemeDark})
        ::SendMessageW(cmbTheme_, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(i18n::Tr(t)));
    return true;
}

void GeneralPage::Load() {
    int lang = 0;
    for (int i = 0; i < langCount_; ++i)
        if (EqualsI(langs_[i].code, draft_.settings.language)) lang = i;
    ::SendMessageW(cmbLang_, CB_SETCURSEL, static_cast<WPARAM>(lang), 0);
    ::SendMessageW(cmbTheme_, CB_SETCURSEL, static_cast<WPARAM>(draft_.settings.theme), 0);
    ::SendMessageW(chkAuto_, BM_SETCHECK, draft_.autostart ? BST_CHECKED : BST_UNCHECKED, 0);
    UpdateAutostartHint();
}

bool GeneralPage::Store(HWND& invalid) {
    (void)invalid;
    const int lang = static_cast<int>(::SendMessageW(cmbLang_, CB_GETCURSEL, 0, 0));
    if (lang >= 0 && lang < langCount_)
        CopyStr(draft_.settings.language, std::size(draft_.settings.language), langs_[lang].code);
    const int th = static_cast<int>(::SendMessageW(cmbTheme_, CB_GETCURSEL, 0, 0));
    if (th >= 0 && th <= 2) draft_.settings.theme = static_cast<Theme>(th);
    draft_.autostart = ::SendMessageW(chkAuto_, BM_GETCHECK, 0, 0) == BST_CHECKED;
    return true;
}

void GeneralPage::UpdateAutostartHint() {
    const bool show = ::SendMessageW(chkAuto_, BM_GETCHECK, 0, 0) == BST_CHECKED && autostart::IsDisabledByUser();
    const bool shown = (::GetWindowLongPtrW(hintAuto_, GWL_STYLE) & WS_VISIBLE) != 0;
    ::ShowWindow(hintAuto_, show ? SW_SHOWNA : SW_HIDE);
    if (show != shown) Relayout();
}

// Acts at once rather than on Save: it changes Explorer's settings, not Awake's, and cannot be undone.
void GeneralPage::ShowAllTrayIcons() {
    unsigned promoted = 0;
    const traypromote::Result r = traypromote::PromoteAll(promoted);
    const bool nothingToDo = r == traypromote::Result::Unchanged || r == traypromote::Result::NotFound;
    WBuf<256> text;
    if (promoted > 0) {  // also after a partial failure: those icons did change
        WBuf<16> count;
        count.AppendUInt(promoted);
        i18n::FmtId(text, S::SetTrayIconsDone, count.view());
    } else {
        text.Assign(i18n::Tr(nothingToDo ? S::SetTrayIconsNone : S::SetTrayIconsFailed));
    }
    ui::SetError(msgIcons_, promoted == 0 && !nothingToDo);
    ::SetWindowTextW(msgIcons_, text.c_str());
    ::ShowWindow(msgIcons_, SW_SHOWNA);
    ::NotifyWinEvent(EVENT_OBJECT_NAMECHANGE, msgIcons_, OBJID_CLIENT, CHILDID_SELF);  // screen readers
    Relayout();  // the message may take more or fewer lines than before
}

void GeneralPage::OnCommand(int id, int code, HWND) {
    if (id == kIdAuto && code == BN_CLICKED) UpdateAutostartHint();
    else if (id == kIdIcons && code == BN_CLICKED) ShowAllTrayIcons();
}

void GeneralPage::DoLayout(ui::Stack& s, int) {
    HFONT font = fonts_.normal.Get();
    const UINT dpi = Dpi();
    const int comboW = ComboWidth(cmbLang_, font, dpi) > ComboWidth(cmbTheme_, font, dpi)
                           ? ComboWidth(cmbLang_, font, dpi)
                           : ComboWidth(cmbTheme_, font, dpi);
    const SIZE toggle = ui::CustomSize(chkAuto_, ui::CustomKind::Toggle, font, dpi, 0);
    s.BeginCard();
    s.Row(lblLang_, descLang_, nullptr, cmbLang_, comboW, FieldHeight(), nullptr, IconFor(lblLang_));
    s.Row(lblTheme_, descTheme_, nullptr, cmbTheme_, comboW, FieldHeight(), nullptr, IconFor(lblTheme_));
    s.Row(lblAuto_, descAuto_, hintAuto_, chkAuto_, toggle.cx, toggle.cy, nullptr, IconFor(lblAuto_));
    if (iconsSupported_) {
        const SIZE t = ui::MeasureWindowText(font, btnIcons_, 0);
        const int bh = t.cy + S_(14) > S_(32) ? t.cy + S_(14) : S_(32);
        s.Row(lblIcons_, descIcons_, msgIcons_, btnIcons_, t.cx + S_(28), bh, nullptr, IconFor(lblIcons_));
    }
    s.EndCard();
}
