// The weekly planner control (Direct2D + DirectWrite).
// (C) 2026 Salvatore Meschini. MIT License.
#include "ui/planner.h"

#include "core/i18n.h"
#include "ui/controls.h"
#include "ui/theme.h"

#include <commctrl.h>
#include <d3d11.h>
#include <windowsx.h>

namespace {

constexpr const wchar_t* kPlannerClass = L"Awake.Planner";
constexpr UINT_PTR kTimerNow = 1;

enum : UINT { kMenuCopyWorkDays = 1, kMenuCopyAll, kMenuClearDay };

// Dynamic Annotation: {608d3df8-8128-4aa7-a428-f55e49267291} and the AccPropServices CLSID/IID.
const GUID kNamePropertyGuid = {0x608d3df8, 0x8128, 0x4aa7, {0xa4, 0x28, 0xf5, 0x5e, 0x49, 0x26, 0x72, 0x91}};
const CLSID kClsidAccPropServices = {0xb5f8350b, 0x0548, 0x48b1, {0xa6, 0xee, 0x88, 0xbd, 0x00, 0xb4, 0xa5, 0xe7}};
const IID kIidAccPropServices = {0x6e26e776, 0x04f0, 0x495d, {0x80, 0xe4, 0x33, 0x30, 0x35, 0x2e, 0x31, 0x69}};

D2D1_COLOR_F Color(COLORREF c, float a = 1.f) {
    return D2D1::ColorF(GetRValue(c) / 255.f, GetGValue(c) / 255.f, GetBValue(c) / 255.f, a);
}

// Direct2D and DirectWrite are loaded on first use (not imported), so they are not mapped while no window is open.
using FnD2D1CreateFactory = HRESULT(WINAPI*)(D2D1_FACTORY_TYPE, REFIID, const D2D1_FACTORY_OPTIONS*, void**);
using FnDWriteCreateFactory = HRESULT(WINAPI*)(DWRITE_FACTORY_TYPE, REFIID, IUnknown**);

template <typename T>
T SystemProc(const wchar_t* dll, const char* name) {
    HMODULE mod = ::GetModuleHandleW(dll);
    if (!mod) mod = ::LoadLibraryExW(dll, nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
    return mod ? reinterpret_cast<T>(reinterpret_cast<void*>(::GetProcAddress(mod, name))) : nullptr;
}

// Renderer policy, shared by every planner in the process. Hardware rendering is tried first; when the device
// cannot be created, or keeps being lost, the planner switches to Direct2D's software rasteriser for good.
//
// The hardware path uses ONE Direct3D 11 device for the whole process, a Direct2D device context per planner and a
// flip-model swap chain per window. The device is created the first time a planner is shown and kept until the app
// exits: creating a Direct3D device per window (what ID2D1HwndRenderTarget does, or releasing ours when the last
// planner closes) leaks kernel handles inside the graphics driver every time. Measured with the self-test: shared
// device = no growth in handles or memory over 300 openings, at the cost of the driver's memory (tens of MB)
// staying allocated once the Schedule page has been shown.
// AWAKE_D2D=software or AWAKE_D2D=hardware in the environment forces one of them (for diagnostics).
// Hardware is the default: it does not leak, but once the Schedule page has been shown the graphics driver keeps
// about 50 MB allocated (measured: 61 MB private bytes instead of 11 MB with software rendering).
constexpr bool kHardwareByDefault = true;

struct RendererPolicy {
    bool decided = false;
    bool hardware = kHardwareByDefault;
    bool hardwareWorked = false;  // a hardware frame was presented at least once
    int lostDevices = 0;
};
RendererPolicy g_renderer;

// The Direct2D and DirectWrite factories are shared by every planner and kept until the app exits: creating and
// releasing them for every window leaves a few kilobytes behind inside Direct2D each time.
ComPtr<ID2D1Factory> g_d2d;
ComPtr<IDWriteFactory> g_dwrite;

struct Gpu {
    ComPtr<ID3D11Device> d3d;
    ComPtr<ID2D1Device> device;
    ComPtr<IDXGIFactory2> dxgi;
};
Gpu g_gpu;

using FnD3D11CreateDevice = HRESULT(WINAPI*)(IDXGIAdapter*, D3D_DRIVER_TYPE, HMODULE, UINT, const D3D_FEATURE_LEVEL*,
                                             UINT, UINT, ID3D11Device**, D3D_FEATURE_LEVEL*, ID3D11DeviceContext**);

bool UseHardware() {
    if (!g_renderer.decided) {
        g_renderer.decided = true;
        wchar_t v[16] = L"";
        if (::GetEnvironmentVariableW(L"AWAKE_D2D", v, 16)) {
            if (EqualsI(v, L"software")) g_renderer.hardware = false;
            else if (EqualsI(v, L"hardware")) g_renderer.hardware = true;
        }
    }
    return g_renderer.hardware;
}

// Hardware that has already worked gets a few more chances (a transient failure, a driver update) before the
// planner settles on software rendering for the rest of the session.
void HardwareFailed() {
    if (g_renderer.hardwareWorked && ++g_renderer.lostDevices <= 3) return;
    g_renderer.hardware = false;
}

bool EnsureFactory() {
    if (g_d2d) return true;
    auto create = SystemProc<FnD2D1CreateFactory>(L"d2d1.dll", "D2D1CreateFactory");
    if (!create) return false;
    // Direct2D 1.1 (needed for device contexts) is always present on Windows 10; fall back to 1.0 anyway.
    if (SUCCEEDED(create(D2D1_FACTORY_TYPE_SINGLE_THREADED, __uuidof(ID2D1Factory1), nullptr,
                         reinterpret_cast<void**>(g_d2d.Put()))))
        return true;
    return SUCCEEDED(create(D2D1_FACTORY_TYPE_SINGLE_THREADED, __uuidof(ID2D1Factory), nullptr,
                            reinterpret_cast<void**>(g_d2d.Put())));
}

bool EnsureGpu() {
    if (g_gpu.device) return true;
    ComPtr<ID2D1Factory1> factory;
    if (!EnsureFactory() || FAILED(g_d2d->QueryInterface(__uuidof(ID2D1Factory1), factory.PutVoid()))) return false;
    auto create = SystemProc<FnD3D11CreateDevice>(L"d3d11.dll", "D3D11CreateDevice");
    if (!create) return false;
    Gpu gpu;
    if (FAILED(create(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, D3D11_CREATE_DEVICE_BGRA_SUPPORT, nullptr, 0,
                      D3D11_SDK_VERSION, gpu.d3d.Put(), nullptr, nullptr)))
        return false;
    ComPtr<IDXGIDevice1> dxgiDevice;
    if (FAILED(gpu.d3d->QueryInterface(__uuidof(IDXGIDevice1), dxgiDevice.PutVoid()))) return false;
    dxgiDevice->SetMaximumFrameLatency(1);
    if (FAILED(factory->CreateDevice(dxgiDevice.Get(), gpu.device.Put()))) return false;
    ComPtr<IDXGIAdapter> adapter;
    if (FAILED(dxgiDevice->GetAdapter(adapter.Put()))) return false;
    if (FAILED(adapter->GetParent(__uuidof(IDXGIFactory2), gpu.dxgi.PutVoid()))) return false;
    g_gpu = gpu;
    return true;
}

void ReleaseGpu() { g_gpu = Gpu{}; }

int Max(int a, int b) { return a > b ? a : b; }
int Min(int a, int b) { return a < b ? a : b; }
int Abs(int a) { return a < 0 ? -a : a; }

void FormatSlotTime(int boundary, wchar_t* out, int cap) {
    SYSTEMTIME st{};
    st.wYear = 2026;
    st.wMonth = 1;
    st.wDay = 5;
    st.wHour = static_cast<WORD>((boundary / 2) % 24);
    st.wMinute = static_cast<WORD>((boundary % 2) * 30);
    if (!::GetTimeFormatEx(LOCALE_NAME_USER_DEFAULT, TIME_NOSECONDS, &st, nullptr, out, cap)) out[0] = 0;
}

}  // namespace

// ---------------------------------------------------------------------------------------------------------------
// Planner
// ---------------------------------------------------------------------------------------------------------------

bool Planner::Create(HWND parent, int id, schedule::WeekMask* mask) {
    HINSTANCE inst = ::GetModuleHandleW(nullptr);
    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    if (!::GetClassInfoExW(inst, kPlannerClass, &wc)) {
        wc.cbSize = sizeof(wc);
        wc.style = CS_DBLCLKS;
        wc.lpfnWndProc = &Planner::Proc;
        wc.hInstance = inst;
        wc.hCursor = ::LoadCursorW(nullptr, IDC_HAND);
        wc.lpszClassName = kPlannerClass;
        if (!::RegisterClassExW(&wc)) return false;
    }
    parent_ = parent;
    mask_ = mask;
    rtl_ = (::GetWindowLongPtrW(parent, GWL_EXSTYLE) & WS_EX_LAYOUTRTL) != 0;
    LoadLabels();
    wchar_t name[128];
    i18n::StripMnemonic(i18n::Tr(S::SchGrid), name, 128);
    // WS_EX_NOINHERITLAYOUT + no WS_EX_LAYOUTRTL: Direct2D does not mirror, so the planner mirrors itself.
    hwnd_ = ::CreateWindowExW(WS_EX_NOINHERITLAYOUT, kPlannerClass, name, WS_CHILD | WS_VISIBLE | WS_TABSTOP | WS_GROUP,
                              0, 0, 10, 10, parent, reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)), inst, this);
    if (!hwnd_) return false;
    ::SetWindowLongPtrW(hwnd_, GWL_EXSTYLE, ::GetWindowLongPtrW(hwnd_, GWL_EXSTYLE) & ~WS_EX_LAYOUTRTL);

    tip_ = ui::CreateTooltip(hwnd_);
    if (tip_) {
        TTTOOLINFOW ti{};
        ti.cbSize = sizeof(ti);
        ti.uFlags = TTF_SUBCLASS;
        ti.hwnd = hwnd_;
        ti.uId = 1;
        ti.lpszText = const_cast<wchar_t*>(L"");
        ::SendMessageW(tip_, TTM_ADDTOOLW, 0, reinterpret_cast<LPARAM>(&ti));
    }
    ::SetCoalescableTimer(hwnd_, kTimerNow, 60000, nullptr, 5000);  // moves the "now" marker
    return true;
}

void Planner::LoadLabels() {
    const wchar_t* loc = i18n::Current().locale;
    if (!::IsValidLocaleName(loc)) loc = LOCALE_NAME_USER_DEFAULT;
    for (int d = 0; d < 7; ++d) {
        if (!::GetLocaleInfoEx(loc, static_cast<LCTYPE>(LOCALE_SDAYNAME1 + d), dayNames_[d], 64)) dayNames_[d][0] = 0;
        if (!::GetLocaleInfoEx(loc, static_cast<LCTYPE>(LOCALE_SABBREVDAYNAME1 + d), dayAbbrev_[d], 32))
            dayAbbrev_[d][0] = 0;
    }
    DWORD first = 0;
    if (::GetLocaleInfoEx(LOCALE_NAME_USER_DEFAULT, LOCALE_IFIRSTDAYOFWEEK | LOCALE_RETURN_NUMBER,
                          reinterpret_cast<LPWSTR>(&first), sizeof(first) / sizeof(wchar_t)))
        firstDay_ = static_cast<int>(first % 7);  // 0 = Monday
    DWORD time24 = 1;
    if (::GetLocaleInfoEx(LOCALE_NAME_USER_DEFAULT, LOCALE_ITIME | LOCALE_RETURN_NUMBER,
                          reinterpret_cast<LPWSTR>(&time24), sizeof(time24) / sizeof(wchar_t)))
        use24h_ = time24 != 0;
    for (int h = 0; h < 24; ++h) {
        SYSTEMTIME st{};
        st.wYear = 2026;
        st.wMonth = 1;
        st.wDay = 5;
        st.wHour = static_cast<WORD>(h);
        if (!::GetTimeFormatEx(LOCALE_NAME_USER_DEFAULT, 0, &st, use24h_ ? L"HH" : L"h tt", hourLabels_[h], 24))
            hourLabels_[h][0] = 0;
    }
}

float Planner::Dpi() const { return static_cast<float>(::GetDpiForWindow(hwnd_)); }

void Planner::CreateTextFormats() {
    if (!g_dwrite) {
        auto create = SystemProc<FnDWriteCreateFactory>(L"dwrite.dll", "DWriteCreateFactory");
        if (!create || FAILED(create(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory),
                                     reinterpret_cast<IUnknown**>(g_dwrite.Put()))))
            return;
    }
    NONCLIENTMETRICSW ncm{};
    ncm.cbSize = sizeof(ncm);
    float size = 12.f;
    const wchar_t* face = L"Segoe UI";
    if (::SystemParametersInfoForDpi(SPI_GETNONCLIENTMETRICS, sizeof(ncm), &ncm, 0, 96)) {
        size = static_cast<float>(ncm.lfMessageFont.lfHeight < 0 ? -ncm.lfMessageFont.lfHeight
                                                                 : ncm.lfMessageFont.lfHeight);
        face = ncm.lfMessageFont.lfFaceName;
    }
    const wchar_t* loc = i18n::Current().locale;
    auto make = [&](DWRITE_FONT_WEIGHT weight, float sz, ComPtr<IDWriteTextFormat>& out) {
        out.Reset();
        if (FAILED(g_dwrite->CreateTextFormat(face, nullptr, weight, DWRITE_FONT_STYLE_NORMAL,
                                              DWRITE_FONT_STRETCH_NORMAL, sz, loc, out.Put())))
            return;
        out->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
        out->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
        out->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
        if (rtl_) out->SetReadingDirection(DWRITE_READING_DIRECTION_RIGHT_TO_LEFT);
    };
    make(DWRITE_FONT_WEIGHT_NORMAL, size, labelFormat_);
    make(DWRITE_FONT_WEIGHT_SEMI_BOLD, size, labelBoldFormat_);
    make(DWRITE_FONT_WEIGHT_NORMAL, size * 0.92f, hourFormat_);
}

namespace {
float TextWidth(IDWriteFactory* f, IDWriteTextFormat* fmt, const wchar_t* text) {
    if (!f || !fmt || !text || !*text) return 0.f;
    ComPtr<IDWriteTextLayout> layout;
    if (FAILED(f->CreateTextLayout(text, static_cast<UINT32>(::wcslen(text)), fmt, 4000.f, 100.f, layout.Put())))
        return 0.f;
    DWRITE_TEXT_METRICS m{};
    layout->GetMetrics(&m);
    return m.widthIncludingTrailingWhitespace;
}
}  // namespace

Planner::Geometry Planner::Measure() const {
    Geometry g{};
    RECT rc{};
    ::GetClientRect(hwnd_, &rc);
    const float scale = Dpi() / 96.f;
    g.width = static_cast<float>(rc.right) / scale;
    g.height = static_cast<float>(rc.bottom) / scale;
    float full = 0.f, abbrev = 0.f;
    for (int d = 0; d < 7; ++d) {
        float a = TextWidth(g_dwrite.Get(), labelBoldFormat_.Get(), dayNames_[d]);
        float b = TextWidth(g_dwrite.Get(), labelBoldFormat_.Get(), dayAbbrev_[d]);
        if (a > full) full = a;
        if (b > abbrev) abbrev = b;
    }
    g.headerH = 24.f;
    // Full day names when the cells stay at least 12 DIPs wide, abbreviations otherwise.
    g.labelW = full + 12.f;
    g.fullNames = true;
    if ((g.width - g.labelW - 8.f) / schedule::kSlots < 12.f) {
        g.labelW = abbrev + 12.f;
        g.fullNames = false;
    }
    g.gridX = g.labelW + 4.f;
    g.gridY = g.headerH;
    g.cellW = (g.width - g.gridX - 2.f) / schedule::kSlots;
    g.cellH = (g.height - g.gridY - 2.f) / schedule::kDays;
    if (g.cellW < 1.f) g.cellW = 1.f;
    if (g.cellH < 1.f) g.cellH = 1.f;
    return g;
}

ID2D1RenderTarget* Planner::Target() const {
    if (context_) return context_.Get();
    return hwndTarget_.Get();
}

bool Planner::CreateBackBuffer() {
    ComPtr<IDXGISurface> surface;
    if (FAILED(swapChain_->GetBuffer(0, __uuidof(IDXGISurface), surface.PutVoid()))) return false;
    const float dpi = Dpi();
    const D2D1_BITMAP_PROPERTIES1 props =
        D2D1::BitmapProperties1(D2D1_BITMAP_OPTIONS_TARGET | D2D1_BITMAP_OPTIONS_CANNOT_DRAW,
                                D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_IGNORE), dpi, dpi);
    if (FAILED(context_->CreateBitmapFromDxgiSurface(surface.Get(), &props, backBuffer_.Put()))) return false;
    context_->SetTarget(backBuffer_.Get());
    context_->SetDpi(dpi, dpi);
    return true;
}

bool Planner::CreateHardwareTarget() {
    if (!EnsureGpu()) return false;
    if (FAILED(g_gpu.device->CreateDeviceContext(D2D1_DEVICE_CONTEXT_OPTIONS_NONE, context_.Put()))) return false;
    RECT rc{};
    ::GetClientRect(hwnd_, &rc);
    DXGI_SWAP_CHAIN_DESC1 desc{};
    desc.Width = static_cast<UINT>(rc.right > 0 ? rc.right : 1);
    desc.Height = static_cast<UINT>(rc.bottom > 0 ? rc.bottom : 1);
    desc.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
    desc.SampleDesc.Count = 1;
    desc.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    desc.BufferCount = 2;
    desc.Scaling = DXGI_SCALING_NONE;
    desc.SwapEffect = DXGI_SWAP_EFFECT_FLIP_SEQUENTIAL;
    desc.AlphaMode = DXGI_ALPHA_MODE_IGNORE;
    if (FAILED(g_gpu.dxgi->CreateSwapChainForHwnd(g_gpu.d3d.Get(), hwnd_, &desc, nullptr, nullptr, swapChain_.Put())))
        return false;
    return CreateBackBuffer();
}

bool Planner::CreateDeviceResources() {
    if (Target()) return true;
    if (!EnsureFactory()) return false;
    if (!labelFormat_) CreateTextFormats();
    hardware_ = UseHardware();
    if (hardware_ && !CreateHardwareTarget()) {
        DiscardDeviceResources();
        HardwareFailed();
        hardware_ = false;
    }
    if (!hardware_) {
        RECT rc{};
        ::GetClientRect(hwnd_, &rc);
        const float dpi = Dpi();
        const D2D1_RENDER_TARGET_PROPERTIES props =
            D2D1::RenderTargetProperties(D2D1_RENDER_TARGET_TYPE_SOFTWARE,
                                         D2D1::PixelFormat(DXGI_FORMAT_UNKNOWN, D2D1_ALPHA_MODE_UNKNOWN), dpi, dpi);
        const D2D1_HWND_RENDER_TARGET_PROPERTIES hprops = D2D1::HwndRenderTargetProperties(
            hwnd_, D2D1::SizeU(static_cast<UINT32>(rc.right), static_cast<UINT32>(rc.bottom)));
        if (FAILED(g_d2d->CreateHwndRenderTarget(props, hprops, hwndTarget_.Put()))) return false;
    }
    if (FAILED(Target()->CreateSolidColorBrush(D2D1::ColorF(0, 0, 0), brush_.Put()))) {
        DiscardDeviceResources();
        return false;
    }
    return true;
}

void Planner::DiscardDeviceResources() {
    brush_.Reset();
    if (context_) context_->SetTarget(nullptr);
    backBuffer_.Reset();
    const bool hadSwapChain = swapChain_.Get() != nullptr;
    swapChain_.Reset();
    context_.Reset();
    hwndTarget_.Reset();
    if (hadSwapChain && g_gpu.d3d) {
        // Direct3D destroys objects lazily: flush now, so that a new flip-model swap chain can be created for the
        // same window straight away.
        ComPtr<ID3D11DeviceContext> immediate;
        g_gpu.d3d->GetImmediateContext(immediate.Put());
        if (immediate) {
            immediate->ClearState();
            immediate->Flush();
        }
    }
}

void Planner::Render() {
    if (!CreateDeviceResources()) return;
    const theme::Palette& p = theme::Colors();
    const Geometry g = Measure();
    ID2D1RenderTarget* t = Target();
    ID2D1SolidColorBrush* b = brush_.Get();
    t->BeginDraw();
    t->SetTransform(D2D1::Matrix3x2F::Identity());
    t->Clear(Color(p.card));

    const float inset = g.cellW >= 8.f ? 1.f : 0.5f;
    const float radius = (g.cellW < g.cellH ? g.cellW : g.cellH) * 0.32f;

    // Hour labels: every 1, 2, 3, 4, 6 or 12 hours, whichever fits.
    float hourW = 0.f;
    for (int h = 0; h < 24; ++h) {
        float w = TextWidth(g_dwrite.Get(), hourFormat_.Get(), hourLabels_[h]);
        if (w > hourW) hourW = w;
    }
    int step = 12;
    for (int s : {1, 2, 3, 4, 6}) {
        if (hourW + 6.f <= s * 2 * g.cellW) {
            step = s;
            break;
        }
    }
    b->SetColor(Color(p.textDim));
    for (int h = 0; h < 24; h += step) {
        const float x = g.gridX + static_cast<float>(h * 2) * g.cellW + 2.f;
        const float w = static_cast<float>(step * 2) * g.cellW;
        const float mx = MirrorX(g, x, w);
        if (hourFormat_)
            t->DrawText(hourLabels_[h], static_cast<UINT32>(::wcslen(hourLabels_[h])), hourFormat_.Get(),
                        D2D1::RectF(mx, 0.f, mx + w, g.headerH - 2.f), b);
    }

    SYSTEMTIME now{};
    ::GetLocalTime(&now);
    const int today = schedule::MondayIndex(now);
    const bool hc = p.highContrast;

    int selR0 = Min(anchorRow_, focusRow_), selR1 = Max(anchorRow_, focusRow_);
    int selS0 = Min(anchorSlot_, focusSlot_), selS1 = Max(anchorSlot_, focusSlot_);
    const bool selection = hasFocus_ && (selR0 != selR1 || selS0 != selS1);

    for (int row = 0; row < schedule::kDays; ++row) {
        const int day = DayOfRow(row);
        const float y = g.gridY + static_cast<float>(row) * g.cellH;
        // Day label.
        const bool isToday = day == today;
        const wchar_t* name = g.fullNames ? dayNames_[day] : dayAbbrev_[day];
        IDWriteTextFormat* fmt = isToday ? labelBoldFormat_.Get() : labelFormat_.Get();
        b->SetColor(Color(isToday && !hc ? p.accent : p.text));
        const float lx = MirrorX(g, 2.f, g.labelW - 4.f);
        if (fmt)
            t->DrawText(name, static_cast<UINT32>(::wcslen(name)), fmt,
                        D2D1::RectF(lx, y, lx + g.labelW - 4.f, y + g.cellH), b);

        const uint64_t bits = mask_ ? mask_->days[static_cast<size_t>(day)] : 0;
        // Inactive cells.
        for (int s = 0; s < schedule::kSlots; ++s) {
            if ((bits >> s) & 1u) continue;
            const float x = MirrorX(g, g.gridX + static_cast<float>(s) * g.cellW, g.cellW);
            const bool hover = row == hoverRow_ && s == hoverSlot_;
            D2D1_ROUNDED_RECT rr = {D2D1::RectF(x + inset, y + inset, x + g.cellW - inset, y + g.cellH - inset), radius,
                                    radius};
            b->SetColor(Color(hover ? p.cellOffHover : p.cellOff));
            t->FillRoundedRectangle(rr, b);
            if (hc) {
                b->SetColor(Color(p.text));
                t->DrawRoundedRectangle(rr, b, 1.f);
            }
        }
        // Active runs merge into pills.
        int s = 0;
        while (s < schedule::kSlots) {
            if (!((bits >> s) & 1u)) {
                ++s;
                continue;
            }
            int e = s;
            while (e < schedule::kSlots && ((bits >> e) & 1u)) ++e;
            const float w = static_cast<float>(e - s) * g.cellW;
            const float x = MirrorX(g, g.gridX + static_cast<float>(s) * g.cellW, w);
            D2D1_ROUNDED_RECT rr = {D2D1::RectF(x + inset, y + inset, x + w - inset, y + g.cellH - inset), radius,
                                    radius};
            b->SetColor(Color(p.accent));
            t->FillRoundedRectangle(rr, b);
            if (row == hoverRow_ && hoverSlot_ >= s && hoverSlot_ < e && !hc) {
                const float hx = MirrorX(g, g.gridX + static_cast<float>(hoverSlot_) * g.cellW, g.cellW);
                b->SetColor(Color(p.accentText, 0.25f));
                t->FillRoundedRectangle(
                    {D2D1::RectF(hx + inset, y + inset, hx + g.cellW - inset, y + g.cellH - inset), radius, radius}, b);
            }
            s = e;
        }
        // Selection overlay.
        if (selection && row >= selR0 && row <= selR1) {
            const float x = MirrorX(g, g.gridX + static_cast<float>(selS0) * g.cellW,
                                    static_cast<float>(selS1 - selS0 + 1) * g.cellW);
            b->SetColor(Color(p.focus, 0.18f));
            t->FillRectangle(D2D1::RectF(x, y, x + static_cast<float>(selS1 - selS0 + 1) * g.cellW, y + g.cellH), b);
        }
        // "Now" marker.
        if (isToday) {
            const float pos = static_cast<float>(now.wHour * 60 + now.wMinute) / 30.f * g.cellW;
            const float x = rtl_ ? g.width - (g.gridX + pos) : g.gridX + pos;
            b->SetColor(Color(p.text));
            t->DrawLine(D2D1::Point2F(x, y - 1.f), D2D1::Point2F(x, y + g.cellH + 1.f), b, 2.f);
            t->FillEllipse(D2D1::Ellipse(D2D1::Point2F(x, y - 1.f), 3.f, 3.f), b);
        }
    }

    // Focus cell.
    if (hasFocus_) {
        const float y = g.gridY + static_cast<float>(focusRow_) * g.cellH;
        const float x = MirrorX(g, g.gridX + static_cast<float>(focusSlot_) * g.cellW, g.cellW);
        b->SetColor(Color(p.focus));
        t->DrawRoundedRectangle(
            {D2D1::RectF(x + 0.5f, y + 0.5f, x + g.cellW - 0.5f, y + g.cellH - 0.5f), radius, radius}, b, 2.f);
    }

    HRESULT hr = t->EndDraw();
    if (SUCCEEDED(hr) && swapChain_) {
        hr = swapChain_->Present(1, 0);
        if (hr == DXGI_STATUS_OCCLUDED) hr = S_OK;
        if (SUCCEEDED(hr)) g_renderer.hardwareWorked = true;
    }
    if (FAILED(hr)) {
        // Lost device (driver update, GPU reset, remote session): recreate everything on the next paint. A GPU that
        // keeps failing is abandoned in favour of the software rasteriser.
        const bool wasHardware = context_.Get() != nullptr;
        DiscardDeviceResources();
        if (wasHardware) {
            ReleaseGpu();
            HardwareFailed();
        }
        ::InvalidateRect(hwnd_, nullptr, FALSE);
    }
}

Planner::Hit Planner::HitTest(int px, int py, int& row, int& slot) const {
    const Geometry g = Measure();
    const float scale = Dpi() / 96.f;
    float x = static_cast<float>(px) / scale, y = static_cast<float>(py) / scale;
    if (rtl_) x = g.width - x;
    row = slot = -1;
    if (y < 0 || x < 0 || x > g.width || y > g.height) return Hit::None;
    if (y < g.gridY) {
        if (x < g.gridX) return Hit::None;
        int hour = static_cast<int>((x - g.gridX) / (2.f * g.cellW));
        slot = Min(Max(hour, 0), 23) * 2;
        return Hit::HourLabel;
    }
    row = Min(Max(static_cast<int>((y - g.gridY) / g.cellH), 0), schedule::kDays - 1);
    if (x < g.gridX) return Hit::DayLabel;
    slot = Min(Max(static_cast<int>((x - g.gridX) / g.cellW), 0), schedule::kSlots - 1);
    return Hit::Cell;
}

void Planner::SetCell(int row, int slot, bool on) {
    if (mask_) schedule::SetSlot(*mask_, DayOfRow(row), slot, on);
}

void Planner::PaintLine(int r0, int s0, int r1, int s1, bool on) {
    // Fast drags skip cells between mouse messages: fill the straight line between them.
    const int steps = Max(Abs(r1 - r0), Abs(s1 - s0));
    for (int i = 0; i <= steps; ++i) {
        const float t = steps ? static_cast<float>(i) / static_cast<float>(steps) : 0.f;
        const float fr = static_cast<float>(r1 - r0) * t, fs = static_cast<float>(s1 - s0) * t;
        const int r = r0 + static_cast<int>(fr + (fr >= 0.f ? 0.5f : -0.5f));
        const int s = s0 + static_cast<int>(fs + (fs >= 0.f ? 0.5f : -0.5f));
        SetCell(Min(Max(r, 0), schedule::kDays - 1), Min(Max(s, 0), schedule::kSlots - 1), on);
    }
}

void Planner::Changed() {
    ::InvalidateRect(hwnd_, nullptr, FALSE);
    ::SendMessageW(parent_, WM_COMMAND, MAKEWPARAM(::GetDlgCtrlID(hwnd_), kChanged), reinterpret_cast<LPARAM>(hwnd_));
    UpdateAccessibleName();
}

void Planner::Refresh() {
    ::InvalidateRect(hwnd_, nullptr, FALSE);
    UpdateAccessibleName();
}

void Planner::OnThemeChanged() {
    ::InvalidateRect(hwnd_, nullptr, FALSE);
    theme::ApplyToControl(tip_, theme::Control::Tooltip);
}

void Planner::WorkWeekLabel(schedule::DayMask days, wchar_t* out, size_t cap) const {
    const wchar_t* names[schedule::kDays];
    for (int d = 0; d < schedule::kDays; ++d) names[d] = dayAbbrev_[d];
    wchar_t range[256];
    schedule::FormatDayRange(days, firstDay_, names, range, std::size(range));
    wchar_t from[32], to[32];
    FormatSlotTime(18, from, 32);  // 09:00, as in schedule::DefaultWeek
    FormatSlotTime(34, to, 32);    // 17:00
    WBuf<64> hours;
    hours.Append(from).Append(L'–').Append(to);
    WBuf<256> label;
    i18n::FmtId(label, S::SchPresetWork, range, hours.view());
    CopyStr(out, cap, label.view());
}

void Planner::DescribeCell(int row, int slot, wchar_t* out, size_t cap, bool withState) const {
    wchar_t from[32], to[32];
    FormatSlotTime(slot, from, 32);
    FormatSlotTime(slot + 1, to, 32);
    WBuf<160> cell;
    i18n::FmtId(cell, S::SchCell, dayNames_[DayOfRow(row)], from, to);
    if (withState) {
        const bool on = mask_ && schedule::IsSlotActive(*mask_, DayOfRow(row), slot);
        WBuf<200> full;
        i18n::FmtId(full, on ? S::SchCellActive : S::SchCellInactive, cell.view());
        CopyStr(out, cap, full.view());
    } else {
        CopyStr(out, cap, cell.view());
    }
}

void Planner::UpdateAccessibleName() {
    if (!hasFocus_) return;
    if (!acc_) {
        if (FAILED(::CoCreateInstance(kClsidAccPropServices, nullptr, CLSCTX_INPROC_SERVER, kIidAccPropServices,
                                      acc_.PutVoid())))
            return;
    }
    wchar_t text[200];
    DescribeCell(focusRow_, focusSlot_, text, 200, true);
    acc_->SetHwndPropStr(hwnd_, static_cast<DWORD>(OBJID_CLIENT), CHILDID_SELF, kNamePropertyGuid, text);
    ::NotifyWinEvent(EVENT_OBJECT_NAMECHANGE, hwnd_, OBJID_CLIENT, CHILDID_SELF);
}

void Planner::UpdateTooltip(int row, int slot) {
    if (!tip_ || (row == lastTipRow_ && slot == lastTipSlot_)) return;
    lastTipRow_ = row;
    lastTipSlot_ = slot;
    wchar_t text[200] = L"";
    if (row >= 0 && slot >= 0) DescribeCell(row, slot, text, 200, false);
    TTTOOLINFOW ti{};
    ti.cbSize = sizeof(ti);
    ti.hwnd = hwnd_;
    ti.uId = 1;
    ti.lpszText = text;
    ::SendMessageW(tip_, TTM_UPDATETIPTEXTW, 0, reinterpret_cast<LPARAM>(&ti));
}

void Planner::MoveFocus(int dRow, int dSlot, bool extend, bool toStart, bool toEnd) {
    focusRow_ = Min(Max(focusRow_ + dRow, 0), schedule::kDays - 1);
    focusSlot_ = Min(Max(focusSlot_ + dSlot, 0), schedule::kSlots - 1);
    if (toStart) focusSlot_ = 0;
    if (toEnd) focusSlot_ = schedule::kSlots - 1;
    if (!extend) {
        anchorRow_ = focusRow_;
        anchorSlot_ = focusSlot_;
    }
    ::InvalidateRect(hwnd_, nullptr, FALSE);
    UpdateAccessibleName();
}

void Planner::ToggleSelection() {
    if (!mask_) return;
    const bool value = !schedule::IsSlotActive(*mask_, DayOfRow(focusRow_), focusSlot_);
    for (int r = Min(anchorRow_, focusRow_); r <= Max(anchorRow_, focusRow_); ++r)
        for (int s = Min(anchorSlot_, focusSlot_); s <= Max(anchorSlot_, focusSlot_); ++s) SetCell(r, s, value);
    Changed();
}

void Planner::ShowDayMenu(int row, POINT screen) {
    UniqueMenu menu(::CreatePopupMenu());
    if (!menu || !mask_) return;
    const UINT rtl = i18n::IsRtl() ? MFT_RIGHTORDER : 0u;
    auto add = [&](UINT id, S text) {
        MENUITEMINFOW mii{};
        mii.cbSize = sizeof(mii);
        mii.fMask = MIIM_FTYPE | MIIM_ID | MIIM_STRING;
        mii.fType = MFT_STRING | rtl;
        mii.wID = id;
        mii.dwTypeData = const_cast<wchar_t*>(i18n::Tr(text));
        ::InsertMenuItemW(menu.Get(), ::GetMenuItemCount(menu.Get()), TRUE, &mii);
    };
    add(kMenuCopyWorkDays, S::SchCopyWorkDays);
    add(kMenuCopyAll, S::SchCopyAll);
    add(kMenuClearDay, S::SchClearDay);
    theme::ApplyMenus();
    UINT flags = TPM_RETURNCMD | TPM_RIGHTBUTTON;
    if (i18n::IsRtl()) flags |= TPM_LAYOUTRTL;
    const UINT cmd = static_cast<UINT>(::TrackPopupMenuEx(menu.Get(), flags, screen.x, screen.y, hwnd_, nullptr));
    const auto src = static_cast<size_t>(DayOfRow(row));
    const uint64_t bits = mask_->days[src];
    if (cmd == kMenuCopyWorkDays) {
        for (size_t d = 0; d < schedule::kDays; ++d)
            if (workDays_ & (1u << d)) mask_->days[d] = bits;
    } else if (cmd == kMenuCopyAll) {
        for (auto& d : mask_->days) d = bits;
    } else if (cmd == kMenuClearDay) {
        mask_->days[src] = 0;
    } else {
        return;
    }
    Changed();
}

LRESULT CALLBACK Planner::Proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    Planner* self = nullptr;
    if (msg == WM_NCCREATE) {
        self = static_cast<Planner*>(reinterpret_cast<CREATESTRUCTW*>(lp)->lpCreateParams);
        self->hwnd_ = hwnd;
        ::SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
    } else {
        self = reinterpret_cast<Planner*>(::GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    }
    if (!self) return ::DefWindowProcW(hwnd, msg, wp, lp);
    LRESULT r = self->OnMessage(msg, wp, lp);
    if (msg == WM_NCDESTROY) {
        ::SetWindowLongPtrW(hwnd, GWLP_USERDATA, 0);
        self->hwnd_ = nullptr;
    }
    return r;
}

LRESULT Planner::OnMessage(UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_PAINT: {
        PAINTSTRUCT ps;
        ::BeginPaint(hwnd_, &ps);
        Render();
        ::EndPaint(hwnd_, &ps);
        return 0;
    }
    case WM_ERASEBKGND: return 1;
    case WM_SIZE:
        if (hwndTarget_) hwndTarget_->Resize(D2D1::SizeU(LOWORD(lp), HIWORD(lp)));
        if (swapChain_) {
            context_->SetTarget(nullptr);
            backBuffer_.Reset();
            const UINT w = LOWORD(lp) > 0 ? LOWORD(lp) : 1u, hh = HIWORD(lp) > 0 ? HIWORD(lp) : 1u;
            if (FAILED(swapChain_->ResizeBuffers(0, w, hh, DXGI_FORMAT_UNKNOWN, 0)) || !CreateBackBuffer())
                DiscardDeviceResources();
        }
        if (tip_) {
            TTTOOLINFOW ti{};
            ti.cbSize = sizeof(ti);
            ti.hwnd = hwnd_;
            ti.uId = 1;
            ::GetClientRect(hwnd_, &ti.rect);
            ::SendMessageW(tip_, TTM_NEWTOOLRECTW, 0, reinterpret_cast<LPARAM>(&ti));
        }
        ::InvalidateRect(hwnd_, nullptr, FALSE);
        return 0;
    case WM_DPICHANGED_AFTERPARENT:
        if (context_) {
            // Keep the swap chain: a new back-buffer bitmap carries the new DPI.
            context_->SetTarget(nullptr);
            backBuffer_.Reset();
            if (!CreateBackBuffer()) DiscardDeviceResources();
        } else if (hwndTarget_) {
            const float dpi = Dpi();
            hwndTarget_->SetDpi(dpi, dpi);
        }
        ::InvalidateRect(hwnd_, nullptr, FALSE);
        return 0;
    case WM_TIMER:
        if (wp == kTimerNow) ::InvalidateRect(hwnd_, nullptr, FALSE);
        return 0;
    case WM_GETDLGCODE: return DLGC_WANTARROWS | DLGC_WANTCHARS;
    case WM_SETFOCUS:
        hasFocus_ = true;
        ::InvalidateRect(hwnd_, nullptr, FALSE);
        UpdateAccessibleName();
        return 0;
    case WM_KILLFOCUS:
        hasFocus_ = false;
        ::InvalidateRect(hwnd_, nullptr, FALSE);
        return 0;
    case WM_KEYDOWN: {
        const bool shift = ::GetKeyState(VK_SHIFT) < 0;
        int horizontal = 0;
        switch (wp) {
        case VK_LEFT: horizontal = rtl_ ? 1 : -1; break;
        case VK_RIGHT: horizontal = rtl_ ? -1 : 1; break;
        case VK_UP: MoveFocus(-1, 0, shift); return 0;
        case VK_DOWN: MoveFocus(1, 0, shift); return 0;
        case VK_HOME: MoveFocus(0, 0, shift, true, false); return 0;
        case VK_END: MoveFocus(0, 0, shift, false, true); return 0;
        case VK_SPACE: ToggleSelection(); return 0;
        default: break;
        }
        if (horizontal) {
            MoveFocus(0, horizontal, shift);
            return 0;
        }
        break;
    }
    case WM_CHAR:
        if (wp == L' ') return 0;
        break;
    case WM_LBUTTONDOWN:
    case WM_LBUTTONDBLCLK:
    case WM_RBUTTONDOWN: {
        ::SetFocus(hwnd_);
        int row = 0, slot = 0;
        const Hit hit = HitTest(GET_X_LPARAM(lp), GET_Y_LPARAM(lp), row, slot);
        const bool left = msg != WM_RBUTTONDOWN;
        if (hit == Hit::Cell) {
            focusRow_ = anchorRow_ = row;
            focusSlot_ = anchorSlot_ = slot;
            dragRow_ = row;
            dragSlot_ = slot;
            if (left) {
                drag_ = Drag::Left;
                dragValue_ = !(mask_ && schedule::IsSlotActive(*mask_, DayOfRow(row), slot));
                SetCell(row, slot, dragValue_);
                Changed();
            } else {
                drag_ = Drag::Right;
                dragValue_ = false;
                rightMoved_ = false;
            }
            ::SetCapture(hwnd_);
        } else if (hit == Hit::DayLabel && mask_) {
            if (left) {
                auto& d = mask_->days[static_cast<size_t>(DayOfRow(row))];
                d = (d == schedule::kAllSlots) ? 0 : schedule::kAllSlots;
                Changed();
            } else {
                POINT pt{GET_X_LPARAM(lp), GET_Y_LPARAM(lp)};
                ::ClientToScreen(hwnd_, &pt);
                ShowDayMenu(row, pt);
            }
        } else if (hit == Hit::HourLabel && mask_ && left) {
            bool all = true;
            for (auto d : mask_->days) all = all && ((d >> slot) & 3u) == 3u;
            for (int r = 0; r < schedule::kDays; ++r) {
                SetCell(r, slot, !all);
                SetCell(r, slot + 1, !all);
            }
            Changed();
        }
        return 0;
    }
    case WM_MOUSEMOVE: {
        int row = 0, slot = 0;
        const Hit hit = HitTest(GET_X_LPARAM(lp), GET_Y_LPARAM(lp), row, slot);
        if (hit != Hit::Cell) row = slot = -1;
        if (row != hoverRow_ || slot != hoverSlot_) {
            hoverRow_ = row;
            hoverSlot_ = slot;
            ::InvalidateRect(hwnd_, nullptr, FALSE);
            TRACKMOUSEEVENT tme{sizeof(tme), TME_LEAVE, hwnd_, 0};
            ::TrackMouseEvent(&tme);
        }
        UpdateTooltip(row, slot);
        if (drag_ != Drag::None && hit == Hit::Cell && (row != dragRow_ || slot != dragSlot_)) {
            if (drag_ == Drag::Right && !rightMoved_) {
                rightMoved_ = true;
                SetCell(dragRow_, dragSlot_, false);
            }
            PaintLine(dragRow_, dragSlot_, row, slot, dragValue_);
            dragRow_ = row;
            dragSlot_ = slot;
            focusRow_ = anchorRow_ = row;
            focusSlot_ = anchorSlot_ = slot;
            Changed();
        }
        return 0;
    }
    case WM_MOUSELEAVE:
        hoverRow_ = hoverSlot_ = -1;
        UpdateTooltip(-1, -1);
        ::InvalidateRect(hwnd_, nullptr, FALSE);
        return 0;
    case WM_LBUTTONUP:
    case WM_RBUTTONUP: {
        const Drag was = drag_;
        drag_ = Drag::None;
        if (::GetCapture() == hwnd_) ::ReleaseCapture();
        if (was == Drag::Right && msg == WM_RBUTTONUP && !rightMoved_) {
            // A right click without dragging opens the day menu.
            POINT pt{GET_X_LPARAM(lp), GET_Y_LPARAM(lp)};
            ::ClientToScreen(hwnd_, &pt);
            ShowDayMenu(dragRow_, pt);
        }
        return 0;
    }
    case WM_CAPTURECHANGED: drag_ = Drag::None; return 0;
    case WM_CONTEXTMENU:
        // The Apps key and Shift+F10 (lp = -1): the day menu at the focused cell. Mouse right-clicks are handled
        // on button-up (a right-drag clears cells instead).
        if (lp == static_cast<LPARAM>(-1)) {
            const Geometry g = Measure();
            const float scale = Dpi() / 96.f;
            POINT pt{static_cast<LONG>((g.gridX + static_cast<float>(focusSlot_) * g.cellW) * scale),
                     static_cast<LONG>((g.gridY + static_cast<float>(focusRow_ + 1) * g.cellH) * scale)};
            if (rtl_) pt.x = static_cast<LONG>(g.width * scale) - pt.x;
            ::ClientToScreen(hwnd_, &pt);
            ShowDayMenu(focusRow_, pt);
        }
        return 0;
    case WM_DESTROY:
        ::KillTimer(hwnd_, kTimerNow);
        if (acc_) {
            MSAAPROPID prop = kNamePropertyGuid;
            acc_->ClearHwndProps(hwnd_, static_cast<DWORD>(OBJID_CLIENT), CHILDID_SELF, &prop, 1);
            acc_.Reset();
        }
        DiscardDeviceResources();
        labelFormat_.Reset();
        labelBoldFormat_.Reset();
        hourFormat_.Reset();
        if (tip_) {
            ::DestroyWindow(tip_);
            tip_ = nullptr;
        }
        return 0;
    default: break;
    }
    return ::DefWindowProcW(hwnd_, msg, wp, lp);
}

void Planner::ReleaseShared() {
    ReleaseGpu();
    g_dwrite.Reset();
    g_d2d.Reset();
}
