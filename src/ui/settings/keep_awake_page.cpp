// Settings > Keep awake: method, key, full key press, idle time.
// (C) 2026 Salvatore Meschini. MIT License.
#include "ui/controls.h"
#include "ui/settings/pages.h"

#include <commctrl.h>

namespace {

enum : int { kIdInput = 1001, kIdPower, kIdBoth, kIdKey, kIdCustom, kIdFull, kIdIdle, kIdSpin, kIdSystem };

constexpr int kKeyMouseIndex = 12;  // after F13..F24
constexpr int kKeyCustomIndex = 13;

int KeyIndexFor(const KeySpec& k) {
    if (k.mouse) return kKeyMouseIndex;
    if (IsPresetKey(k.vk)) return k.vk - VK_F13;
    return kKeyCustomIndex;
}

bool Checked(HWND h) { return ::SendMessageW(h, BM_GETCHECK, 0, 0) == BST_CHECKED; }
void SetChecked(HWND h, bool on) { ::SendMessageW(h, BM_SETCHECK, on ? BST_CHECKED : BST_UNCHECKED, 0); }

}  // namespace

bool KeepAwakePage::Build() {
    rdoInput_ = Add(L"BUTTON", i18n::Tr(S::MethodInput), BS_AUTORADIOBUTTON | WS_TABSTOP | WS_GROUP, kIdInput);
    rdoPower_ = Add(L"BUTTON", i18n::Tr(S::MethodPower), BS_AUTORADIOBUTTON, kIdPower);
    rdoSystem_ = Add(L"BUTTON", i18n::Tr(S::MethodSystem), BS_AUTORADIOBUTTON, kIdSystem);
    rdoBoth_ = Add(L"BUTTON", i18n::Tr(S::MethodBoth), BS_AUTORADIOBUTTON, kIdBoth);
    for (HWND r : {rdoInput_, rdoPower_, rdoSystem_, rdoBoth_}) ui::MakeCustom(r, ui::CustomKind::Radio);

    lblKey_ = AddTitle(S::SetKey, 0xE765);  // keyboard
    descKey_ = AddDesc(S::SetKeyDesc);
    cmbKey_ = Add(L"COMBOBOX", L"", CBS_DROPDOWNLIST | WS_TABSTOP | WS_VSCROLL | WS_GROUP, kIdKey);
    lblCustom_ = AddTitle(S::SetCustomKey, 0xE943);  // { }: a code
    descCustom_ = AddDesc(S::SetCustomKeyDesc);
    edtCustom_ = Add(L"EDIT", L"", ES_LEFT | ES_AUTOHSCROLL | WS_TABSTOP | WS_GROUP, kIdCustom, WS_EX_CLIENTEDGE);
    lblFull_ = AddTitle(S::SetFullPress, 0xE7C9);  // finger pressing
    descFull_ = AddDesc(S::SetFullPressDesc);
    chkFull_ = AddToggle(S::SetFullPress, kIdFull);
    lblIdle_ = AddTitle(S::SetIdle, 0xE823);  // clock
    descIdle_ = AddDesc(S::SetIdleDesc);
    edtIdle_ =
        Add(L"EDIT", L"", ES_LEFT | ES_NUMBER | ES_AUTOHSCROLL | WS_TABSTOP | WS_GROUP, kIdIdle, WS_EX_CLIENTEDGE);
    spnIdle_ = Add(UPDOWN_CLASSW, L"",
                   UDS_SETBUDDYINT | UDS_ALIGNRIGHT | UDS_ARROWKEYS | UDS_NOTHOUSANDS | UDS_HOTTRACK, kIdSpin);

    for (int f = 13; f <= 24; ++f) {
        WBuf<64> name;
        name.Append(L"F").AppendUInt(static_cast<uint64_t>(f));
        WBuf<64> text;
        if (f == 15) i18n::FmtId(text, S::KeyRecommended, name.view());
        else text.Assign(name.view());
        ::SendMessageW(cmbKey_, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(text.c_str()));
    }
    ::SendMessageW(cmbKey_, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(i18n::Tr(S::KeyMouse)));
    ::SendMessageW(cmbKey_, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(i18n::Tr(S::KeyCustom)));
    ::SendMessageW(edtCustom_, EM_SETLIMITTEXT, 4, 0);
    ::SendMessageW(edtIdle_, EM_SETLIMITTEXT, 3, 0);
    ::SendMessageW(spnIdle_, UDM_SETBUDDY, reinterpret_cast<WPARAM>(edtIdle_), 0);
    ::SendMessageW(spnIdle_, UDM_SETRANGE32, kIdleMin, kIdleMax);

    const UINT dpi = Dpi();
    ui::AddTooltip(tip_, hwnd_, rdoInput_, i18n::Tr(S::MethodInputTip), dpi);
    ui::AddTooltip(tip_, hwnd_, rdoPower_, i18n::Tr(S::MethodPowerTip), dpi);
    ui::AddTooltip(tip_, hwnd_, rdoSystem_, i18n::Tr(S::MethodSystemTip), dpi);
    ui::AddTooltip(tip_, hwnd_, rdoBoth_, i18n::Tr(S::MethodBothTip), dpi);
    ui::AddTooltip(tip_, hwnd_, chkFull_, i18n::Tr(S::SetFullPressTip), dpi);
    return true;
}

void KeepAwakePage::Load() {
    const Settings& s = draft_.settings;
    SetChecked(rdoInput_, s.method == Method::Input);
    SetChecked(rdoPower_, s.method == Method::PowerRequest);
    SetChecked(rdoSystem_, s.method == Method::SystemOnly);
    SetChecked(rdoBoth_, s.method == Method::Both);
    ::SendMessageW(cmbKey_, CB_SETCURSEL, static_cast<WPARAM>(KeyIndexFor(s.key)), 0);
    if (!s.key.mouse && !IsPresetKey(s.key.vk)) {
        WBuf<8> hex;
        hex.Append(L"0x").AppendHex(s.key.vk, 2);
        ::SetWindowTextW(edtCustom_, hex.c_str());
    } else {
        ::SetWindowTextW(edtCustom_, L"");
    }
    SetChecked(chkFull_, s.fullKeyPress);
    ::SendMessageW(spnIdle_, UDM_SETPOS32, 0, s.idleSeconds);
    UpdateEnabling();
}

bool KeepAwakePage::Store(HWND& invalid) {
    Settings& s = draft_.settings;
    s.method = Checked(rdoPower_)    ? Method::PowerRequest
               : Checked(rdoSystem_) ? Method::SystemOnly
               : Checked(rdoBoth_)   ? Method::Both
                                     : Method::Input;
    s.fullKeyPress = Checked(chkFull_);
    const bool keys = UsesInput(s.method);
    bool ok = true;

    // Idle seconds (ignored, and not validated, while the key options are off).
    wchar_t buf[16];
    ::GetWindowTextW(edtIdle_, buf, 16);
    uint32_t idle = 0;
    const bool idleOk = ParseUInt(Trim(buf), 100000, idle) && idle >= static_cast<uint32_t>(kIdleMin) &&
                        idle <= static_cast<uint32_t>(kIdleMax);
    if (idleOk) s.idleSeconds = static_cast<int>(idle);
    idleInvalid_ = keys && !idleOk;
    if (idleInvalid_) {
        ok = false;
        invalid = edtIdle_;
    }

    // Key.
    const int key = static_cast<int>(::SendMessageW(cmbKey_, CB_GETCURSEL, 0, 0));
    customInvalid_ = false;
    if (key >= 0 && key < kKeyMouseIndex) {
        s.key = {static_cast<uint8_t>(VK_F13 + key), false};
    } else if (key == kKeyMouseIndex) {
        s.key = {VK_F15, true};
    } else if (key == kKeyCustomIndex && keys) {
        ::GetWindowTextW(edtCustom_, buf, 16);
        uint32_t vk = 0;
        if (ParseHex(Trim(buf), 0xFF, vk) && IsKeyAllowed(vk)) {
            s.key = {static_cast<uint8_t>(vk), false};
        } else {
            customInvalid_ = true;
            if (ok) invalid = edtCustom_;
            ok = false;
        }
    }
    ::SetWindowTextW(descIdle_, i18n::Tr(idleInvalid_ ? S::SetIdleInvalid : S::SetIdleDesc));
    ::SetWindowTextW(descCustom_, i18n::Tr(customInvalid_ ? S::SetCustomKeyInvalid : S::SetCustomKeyDesc));
    UpdateEnabling();     // also shows the error colours
    if (!ok) Relayout();  // an error message may need more lines
    return ok;
}

void KeepAwakePage::UpdateEnabling() {
    const bool keys = !Checked(rdoPower_) && !Checked(rdoSystem_);
    const int key = static_cast<int>(::SendMessageW(cmbKey_, CB_GETCURSEL, 0, 0));
    for (HWND h : {cmbKey_, edtIdle_, spnIdle_}) ::EnableWindow(h, keys);
    ui::SetDimmed(descKey_, !keys);
    for (HWND h : {lblKey_, lblIdle_}) SetTitleDimmed(h, !keys);
    // A description is dimmed when its field is disabled, red while it shows a validation error, normal otherwise.
    if (!keys) ui::SetDimmed(descIdle_, true);
    else ui::SetError(descIdle_, idleInvalid_);
    const bool custom = keys && key == kKeyCustomIndex;
    ::EnableWindow(edtCustom_, custom);
    SetTitleDimmed(lblCustom_, !custom);
    if (!custom) ui::SetDimmed(descCustom_, true);
    else ui::SetError(descCustom_, customInvalid_);
    const bool full = keys && key != kKeyMouseIndex;
    ::EnableWindow(chkFull_, full);
    SetTitleDimmed(lblFull_, !full);
    ui::SetDimmed(descFull_, !full);
}

void KeepAwakePage::OnCommand(int id, int code, HWND) {
    if ((id == kIdInput || id == kIdPower || id == kIdSystem || id == kIdBoth) && code == BN_CLICKED) {
        UpdateEnabling();
    } else if (id == kIdKey && code == CBN_SELCHANGE) {
        UpdateEnabling();
    } else if (id == kIdCustom && code == EN_CHANGE && customInvalid_) {
        customInvalid_ = false;
        ::SetWindowTextW(descCustom_, i18n::Tr(S::SetCustomKeyDesc));
        UpdateEnabling();
        Relayout();
    } else if (id == kIdIdle && code == EN_CHANGE && idleInvalid_) {
        idleInvalid_ = false;
        ::SetWindowTextW(descIdle_, i18n::Tr(S::SetIdleDesc));
        UpdateEnabling();
        Relayout();
    }
}

void KeepAwakePage::DoLayout(ui::Stack& s, int) {
    HFONT font = fonts_.normal.Get();
    const UINT dpi = Dpi();
    const SIZE toggle = ui::CustomSize(chkFull_, ui::CustomKind::Toggle, font, dpi, 0);
    int comboW = 0;
    for (int i = 0; i < 14; ++i) {
        wchar_t buf[128] = L"";
        // CB_ERR (-1): the item is missing (adding it failed); measure nothing rather than an unset buffer.
        const LRESULT len = ::SendMessageW(cmbKey_, CB_GETLBTEXTLEN, static_cast<WPARAM>(i), 0);
        if (len < 0 || len >= 127) continue;
        ::SendMessageW(cmbKey_, CB_GETLBTEXT, static_cast<WPARAM>(i), reinterpret_cast<LPARAM>(buf));
        const int w = ui::MeasureText(font, buf, 0).cx;
        if (w > comboW) comboW = w;
    }
    comboW += S_(48);
    if (comboW < S_(180)) comboW = S_(180);
    if (comboW > S_(320)) comboW = S_(320);

    s.BeginCard();
    for (HWND r : {rdoInput_, rdoPower_, rdoSystem_, rdoBoth_}) {
        const SIZE sz = ui::CustomSize(r, ui::CustomKind::Radio, font, dpi, s.InnerWidth());
        s.Full(r, sz.cy, 2);
    }
    s.EndCard();

    s.BeginCard();
    s.Row(lblKey_, descKey_, nullptr, cmbKey_, comboW, FieldHeight(), nullptr, IconFor(lblKey_));
    s.Row(lblCustom_, descCustom_, nullptr, edtCustom_, S_(96), FieldHeight(), nullptr, IconFor(lblCustom_));
    s.Row(lblFull_, descFull_, nullptr, chkFull_, toggle.cx, toggle.cy, nullptr, IconFor(lblFull_));
    s.Row(lblIdle_, descIdle_, nullptr, edtIdle_, S_(96), FieldHeight(), spnIdle_, IconFor(lblIdle_));
    s.EndCard();
}
