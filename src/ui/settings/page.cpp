// Settings page base.
// (C) 2026 Salvatore Meschini. MIT License.
#include "ui/settings/page.h"

#include "ui/controls.h"
#include "ui/theme.h"

#include <commctrl.h>

namespace {
constexpr const wchar_t* kPageClass = L"Awake.SettingsPage";
}

Page::~Page() {
    if (hwnd_) ::DestroyWindow(hwnd_);
}

bool Page::Create(HWND parent) {
    HINSTANCE inst = ::GetModuleHandleW(nullptr);
    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    if (!::GetClassInfoExW(inst, kPageClass, &wc)) {
        wc.cbSize = sizeof(wc);
        wc.lpfnWndProc = &Page::Proc;
        wc.hInstance = inst;
        wc.hCursor = ::LoadCursorW(nullptr, IDC_ARROW);
        wc.lpszClassName = kPageClass;
        if (!::RegisterClassExW(&wc)) return false;
    }
    // Hidden until selected; WS_EX_CONTROLPARENT lets the dialog manager walk into the page's controls.
    if (!::CreateWindowExW(WS_EX_CONTROLPARENT, kPageClass, L"", WS_CHILD | WS_CLIPCHILDREN, 0, 0, 10, 10, parent,
                           nullptr, inst, this))
        return false;
    // WS_GROUP: the arrow keys of the navigation tabs stop here instead of walking into the page.
    title_ = Add(L"STATIC", i18n::Tr(titleId_), SS_LEFT | SS_NOPREFIX | WS_GROUP, ui::kIdHeaderFirst);
    tip_ = ui::CreateTooltip(hwnd_);
    if (!Build()) return false;
    OnFontsChanged();
    ApplyTheme();
    return true;
}

LRESULT CALLBACK Page::Proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    Page* self = nullptr;
    if (msg == WM_NCCREATE) {
        self = static_cast<Page*>(reinterpret_cast<CREATESTRUCTW*>(lp)->lpCreateParams);
        self->hwnd_ = hwnd;
        ::SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
    } else {
        self = reinterpret_cast<Page*>(::GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    }
    if (!self) return ::DefWindowProcW(hwnd, msg, wp, lp);
    const LRESULT r = self->OnMessage(msg, wp, lp);
    if (msg == WM_NCDESTROY) {
        ::SetWindowLongPtrW(hwnd, GWLP_USERDATA, 0);
        self->hwnd_ = nullptr;
        self->tip_ = nullptr;  // owned by the page window, destroyed with it
    }
    return r;
}

LRESULT Page::OnMessage(UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_COMMAND: OnCommand(LOWORD(wp), HIWORD(wp), reinterpret_cast<HWND>(lp)); return 0;
    case WM_CTLCOLORSTATIC:
    case WM_CTLCOLORBTN: {
        HDC dc = reinterpret_cast<HDC>(wp);
        HWND ctl = reinterpret_cast<HWND>(lp);
        if (HBRUSH custom = OnCtlColor(dc, ctl)) return reinterpret_cast<LRESULT>(custom);
        return reinterpret_cast<LRESULT>(ui::CtlColorStatic(dc, ctl));
    }
    case WM_CTLCOLOREDIT:
    case WM_CTLCOLORLISTBOX: return reinterpret_cast<LRESULT>(ui::CtlColorEdit(reinterpret_cast<HDC>(wp)));
    case WM_ERASEBKGND: return 1;
    case WM_DESTROY: OnDestroy(); return 0;
    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC dc = ::BeginPaint(hwnd_, &ps);
        RECT rc;
        ::GetClientRect(hwnd_, &rc);
        ui::PaintBackground(dc, rc, cards_, cardCount_, Dpi());
        ::EndPaint(hwnd_, &ps);
        return 0;
    }
    default: break;
    }
    return ::DefWindowProcW(hwnd_, msg, wp, lp);
}

int Page::Layout(int width, int height) {
    lastWidth_ = width;
    lastHeight_ = height;
    const int margin = S_(24);
    ui::Stack s(fonts_.normal.Get(), Dpi(), margin, width - 2 * margin, S_(16));
    s.Text(title_, fonts_.title.Get(), 14);
    DoLayout(s, height);
    cardCount_ = s.CardCount();
    for (int i = 0; i < cardCount_; ++i) cards_[i] = s.Cards()[i];
    ::InvalidateRect(hwnd_, nullptr, TRUE);
    return s.Y() + ReserveHeight() + S_(8);
}

void Page::Relayout() {
    if (lastWidth_ > 0) Layout(lastWidth_, lastHeight_);
}

void Page::ApplyTheme() {
    for (HWND c = ::GetWindow(hwnd_, GW_CHILD); c; c = ::GetWindow(c, GW_HWNDNEXT)) {
        wchar_t cls[32];
        ::GetClassNameW(c, cls, 32);
        if (EqualsI(cls, L"Button")) theme::ApplyToControl(c, theme::Control::Button);
        else if (EqualsI(cls, L"Edit")) theme::ApplyToControl(c, theme::Control::Edit);
        else if (EqualsI(cls, L"ComboBox")) theme::ApplyToControl(c, theme::Control::Combo);
        else if (EqualsI(cls, UPDOWN_CLASSW)) theme::ApplyToControl(c, theme::Control::Spin);
    }
    if (tip_) theme::ApplyToControl(tip_, theme::Control::Tooltip);
    ::RedrawWindow(hwnd_, nullptr, nullptr, RDW_INVALIDATE | RDW_ERASE | RDW_ALLCHILDREN);
}

void Page::OnFontsChanged() {
    ui::SetFontForChildren(hwnd_, fonts_.normal.Get());
    ::SendMessageW(title_, WM_SETFONT, reinterpret_cast<WPARAM>(fonts_.title.Get()), FALSE);
}

HWND Page::Add(const wchar_t* cls, const wchar_t* text, DWORD style, int id, DWORD exStyle) {
    return ui::Child(hwnd_, cls, text, style, id, exStyle);
}

HWND Page::AddTitle(S text, wchar_t glyph) {
    HWND title = Add(L"STATIC", i18n::Tr(text), SS_LEFT | WS_GROUP, nextTitleId_++);
    if (glyph && title && rowIconCount_ < kMaxRowIcons) {
        if (HWND icon = ui::CreateRowIcon(hwnd_, glyph, &fonts_)) rowIcons_[rowIconCount_++] = {title, icon};
    }
    return title;
}

HWND Page::IconFor(HWND title) const {
    for (int i = 0; i < rowIconCount_; ++i)
        if (rowIcons_[i].title == title) return rowIcons_[i].icon;
    return nullptr;
}

void Page::SetTitleDimmed(HWND title, bool dimmed) const {
    ui::SetDimmed(title, dimmed);
    if (HWND icon = IconFor(title)) ui::SetDimmed(icon, dimmed);
}

HWND Page::AddDesc(S text) { return Add(L"STATIC", i18n::Tr(text), SS_LEFT | SS_NOPREFIX, nextDescId_++); }

HWND Page::AddToggle(S text, int id) {
    HWND h = Add(L"BUTTON", i18n::Tr(text), BS_AUTOCHECKBOX | WS_TABSTOP | WS_GROUP, id);
    ui::MakeCustom(h, ui::CustomKind::Toggle);
    return h;
}

UINT Page::Dpi() const { return hwnd_ ? ::GetDpiForWindow(hwnd_) : 96; }

int Page::FieldHeight() const { return ui::LineHeight(fonts_.normal.Get()) + S_(12); }
