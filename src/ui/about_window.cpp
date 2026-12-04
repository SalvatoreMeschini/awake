// About window.
// (C) 2026 Salvatore Meschini. MIT License.
#include "ui/about_window.h"

#include "app/app.h"
#include "core/i18n.h"
#include "ui/controls.h"
#include "ui/led_icon.h"
#include "ui/theme.h"
#include "util/buildinfo.h"

namespace {

constexpr const wchar_t* kClass = L"Awake.About";
constexpr int kIdCopy = 1001;

// Reads the file version from the VERSIONINFO resource (VS_FIXEDFILEINFO), without version.dll.
void ReadVersion(WBuf<32>& out) {
    out.Assign(L"1.1.0");  // keep in step with AWAKE_VERSION_STR in res/resource.h
    HRSRC res = ::FindResourceW(nullptr, MAKEINTRESOURCEW(VS_VERSION_INFO), MAKEINTRESOURCEW(16) /* RT_VERSION */);
    if (!res) return;
    HGLOBAL mem = ::LoadResource(nullptr, res);
    const auto* data = static_cast<const BYTE*>(mem ? ::LockResource(mem) : nullptr);
    const DWORD size = ::SizeofResource(nullptr, res);
    if (!data || size < sizeof(VS_FIXEDFILEINFO)) return;
    for (DWORD i = 0; i + sizeof(VS_FIXEDFILEINFO) <= size; i += 4) {
        const auto* ffi = reinterpret_cast<const VS_FIXEDFILEINFO*>(data + i);
        if (ffi->dwSignature == 0xFEEF04BD) {
            out.Clear();
            out.AppendUInt(HIWORD(ffi->dwFileVersionMS)).Append(L'.').AppendUInt(LOWORD(ffi->dwFileVersionMS));
            out.Append(L'.').AppendUInt(HIWORD(ffi->dwFileVersionLS));
            if (LOWORD(ffi->dwFileVersionLS)) out.Append(L'.').AppendUInt(LOWORD(ffi->dwFileVersionLS));
            return;
        }
    }
}

int Max(int a, int b) { return a > b ? a : b; }

}  // namespace

AboutWindow::AboutWindow() : Window(WindowKind::About) {}

AboutWindow::~AboutWindow() { DestroySilently(); }

bool AboutWindow::Create() {
    if (!RegisterWindowClass(kClass)) return false;
    ReadVersion(version_);
    const POINT pt = InitialPoint(nullptr);
    wchar_t title[128];
    i18n::StripMnemonic(i18n::Tr(S::AboutTitle), title, 128);
    if (!CreateTopLevel(kClass, title, WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_CLIPCHILDREN, 0, pt)) return false;
    fonts_.Create(::GetDpiForWindow(hwnd_));

    using ui::Child;
    HWND p = hwnd_;
    const DWORD centred = SS_CENTER | SS_NOPREFIX;
    name_ = Child(p, L"STATIC", L"Awake", centred, ui::kIdCardTitleFirst);
    WBuf<64> v;
    i18n::FmtId(v, S::AboutVersion, version_.view());
    version_s_ = Child(p, L"STATIC", v.c_str(), centred, ui::kIdCardTitleFirst + 1);
    tagline_ = Child(p, L"STATIC", i18n::Tr(S::AboutTagline), centred, ui::kIdCardDescFirst);
    copyright_ = Child(p, L"STATIC", L"\x00A9 2026 Salvatore Meschini", centred, ui::kIdCardTitleFirst + 2);
    license_ = Child(p, L"STATIC", i18n::Tr(S::AboutLicense), centred, ui::kIdCardDescFirst + 1);
    WBuf<32> date;
    buildinfo::Date(date);
    WBuf<64> tc;
    buildinfo::Toolchain(tc);
    WBuf<128> line;
    i18n::FmtId(line, S::AboutBuilt, date.view());
    built_ = Child(p, L"STATIC", line.c_str(), centred, ui::kIdCardDescFirst + 2);
    i18n::FmtId(line, S::AboutCompiler, tc.view());
    compiler_ = Child(p, L"STATIC", line.c_str(), centred, ui::kIdCardDescFirst + 3);
    i18n::FmtId(line, S::AboutArch, buildinfo::Arch());
    arch_ = Child(p, L"STATIC", line.c_str(), centred, ui::kIdCardDescFirst + 4);
    btnCopy_ = Child(p, L"BUTTON", i18n::Tr(S::AboutCopy), BS_PUSHBUTTON | WS_TABSTOP | WS_GROUP, kIdCopy);
    btnClose_ = Child(p, L"BUTTON", i18n::Tr(S::BtnClose), BS_DEFPUSHBUTTON | WS_TABSTOP, IDCANCEL);

    ui::SetFontForChildren(hwnd_, fonts_.normal.Get());
    ::SendMessageW(name_, WM_SETFONT, reinterpret_cast<WPARAM>(fonts_.large.Get()), FALSE);
    ApplyTheme();
    Layout();
    FitToWorkArea(true, nullptr);
    ::ShowWindow(hwnd_, SW_SHOW);
    ::SetForegroundWindow(hwnd_);
    ::SetFocus(btnClose_);
    return true;
}

void AboutWindow::CreateLed() {
    const UINT dpi = ::GetDpiForWindow(hwnd_);
    const int size = ui::Scale(64, dpi);
    if (size == ledSize_ && ledBitmap_) return;
    ledSize_ = size;
    ledBitmap_.Reset(led::CreateBitmap(Led::Green, size));
}

void AboutWindow::Layout() {
    const UINT dpi = ::GetDpiForWindow(hwnd_);
    auto S_ = [dpi](int v) { return ui::Scale(v, dpi); };
    HFONT font = fonts_.normal.Get();
    const int margin = S_(16), pad = S_(20);
    int contentW = S_(320);
    for (HWND h : {version_s_, tagline_, copyright_, license_, built_, compiler_, arch_})
        contentW = Max(contentW, ui::MeasureWindowText(font, h, 0).cx);
    contentW = Max(contentW, ui::MeasureWindowText(fonts_.large.Get(), name_, 0).cx);
    if (contentW > S_(520)) contentW = S_(520);
    const int clientW = contentW + 2 * margin + 2 * pad;
    const int x = margin + pad;

    CreateLed();
    int y = margin + pad;
    led_ = {(clientW - ledSize_) / 2, y, (clientW + ledSize_) / 2, y + ledSize_};
    y += ledSize_ + S_(10);
    auto place = [&](HWND h, HFONT f, int after) {
        SIZE s = ui::MeasureWindowText(f, h, contentW);
        ui::Place(h, x, y, contentW, s.cy);
        y += s.cy + after;
    };
    place(name_, fonts_.large.Get(), S_(2));
    place(version_s_, font, S_(2));
    place(tagline_, font, S_(14));
    place(copyright_, font, S_(2));
    place(license_, font, S_(14));
    place(built_, font, S_(2));
    place(compiler_, font, S_(2));
    place(arch_, font, 0);
    y += pad;
    card_ = {margin, margin, clientW - margin, y};
    y += S_(14);

    SIZE c1 = ui::MeasureWindowText(font, btnCopy_, 0), c2 = ui::MeasureWindowText(font, btnClose_, 0);
    const int bw = Max(Max(c1.cx, c2.cx) + S_(32), S_(100));
    const int bh = Max(c1.cy + S_(14), S_(32));
    ui::Place(btnClose_, clientW - margin - bw, y, bw, bh);
    ui::Place(btnCopy_, clientW - margin - 2 * bw - S_(8), y, bw, bh);
    y += bh + margin;
    SetClientSize(clientW, y);
    ::InvalidateRect(hwnd_, nullptr, TRUE);
}

void AboutWindow::CopyInfo() {
    WBuf<1024> text;
    wchar_t buf[256];
    text.Append(L"Awake ").Append(version_.view()).Append(L"\r\n");
    for (HWND h : {copyright_, license_, built_, compiler_, arch_}) {
        ::GetWindowTextW(h, buf, 256);
        text.Append(buf).Append(L"\r\n");
    }
    if (!::OpenClipboard(hwnd_)) return;
    ::EmptyClipboard();
    const size_t bytes = (text.size() + 1) * sizeof(wchar_t);
    HGLOBAL mem = ::GlobalAlloc(GMEM_MOVEABLE, bytes);
    if (mem) {
        void* dst = ::GlobalLock(mem);
        if (dst) {
            ::CopyMemory(dst, text.c_str(), bytes);
            ::GlobalUnlock(mem);
            if (!::SetClipboardData(CF_UNICODETEXT, mem)) ::GlobalFree(mem);
        } else {
            ::GlobalFree(mem);
        }
    }
    ::CloseClipboard();
}

void AboutWindow::ApplyTheme() {
    theme::ApplyToWindow(hwnd_);
    theme::ApplyToControl(btnCopy_, theme::Control::Button);
    theme::ApplyToControl(btnClose_, theme::Control::Button);
    ::RedrawWindow(hwnd_, nullptr, nullptr, RDW_INVALIDATE | RDW_ERASE | RDW_ALLCHILDREN | RDW_FRAME);
}

void AboutWindow::Relocalize() {
    DestroySilently();
    ledBitmap_.Reset();
    ledSize_ = 0;
    Create();
}

LRESULT AboutWindow::OnMessage(UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_COMMAND:
        if (LOWORD(wp) == IDCANCEL || LOWORD(wp) == IDOK) ::DestroyWindow(hwnd_);
        else if (LOWORD(wp) == kIdCopy) CopyInfo();
        return 0;
    case WM_CTLCOLORSTATIC:
    case WM_CTLCOLORBTN: {
        HWND ctl = reinterpret_cast<HWND>(lp);
        HDC dc = reinterpret_cast<HDC>(wp);
        if (ctl == btnCopy_ || ctl == btnClose_) {
            ::SetBkColor(dc, theme::Colors().window);
            return reinterpret_cast<LRESULT>(theme::WindowBrush());
        }
        return reinterpret_cast<LRESULT>(ui::CtlColorStatic(dc, ctl));
    }
    case WM_ERASEBKGND: return 1;
    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC dc = ::BeginPaint(hwnd_, &ps);
        RECT rc;
        ::GetClientRect(hwnd_, &rc);
        ui::PaintBackground(dc, rc, &card_, 1, ::GetDpiForWindow(hwnd_));
        if (ledBitmap_) {
            HDC mem = ::CreateCompatibleDC(dc);
            if (mem) {
                HGDIOBJ old = ::SelectObject(mem, ledBitmap_.Get());
                // Mirroring must not flip the LED's highlight in right-to-left layouts.
                const DWORD layout = ::GetLayout(dc);
                if (layout & LAYOUT_RTL) ::SetLayout(dc, layout | LAYOUT_BITMAPORIENTATIONPRESERVED);
                BLENDFUNCTION bf{AC_SRC_OVER, 0, 255, AC_SRC_ALPHA};
                ::GdiAlphaBlend(dc, led_.left, led_.top, ledSize_, ledSize_, mem, 0, 0, ledSize_, ledSize_, bf);
                if (layout & LAYOUT_RTL) ::SetLayout(dc, layout);
                ::SelectObject(mem, old);
                ::DeleteDC(mem);
            }
        }
        ::EndPaint(hwnd_, &ps);
        return 0;
    }
    case WM_DPICHANGED: {
        fonts_.Create(HIWORD(wp));
        ui::SetFontForChildren(hwnd_, fonts_.normal.Get());
        ::SendMessageW(name_, WM_SETFONT, reinterpret_cast<WPARAM>(fonts_.large.Get()), FALSE);
        const RECT* r = reinterpret_cast<const RECT*>(lp);
        ::SetWindowPos(hwnd_, nullptr, r->left, r->top, r->right - r->left, r->bottom - r->top,
                       SWP_NOZORDER | SWP_NOACTIVATE);
        Layout();
        return 0;
    }
    case WM_CLOSE: ::DestroyWindow(hwnd_); return 0;
    default: break;
    }
    return ::DefWindowProcW(hwnd_, msg, wp, lp);
}
