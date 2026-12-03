// Top-level window base.
// (C) 2026 Salvatore Meschini. MIT License.
#include "ui/window.h"

#include "app/app.h"
#include "ui/theme.h"

// Derived classes destroy their window in their own destructor (the virtual OnMessage must still exist then).
Window::~Window() = default;

bool Window::RegisterWindowClass(const wchar_t* cls, UINT style) {
    HINSTANCE inst = ::GetModuleHandleW(nullptr);
    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    if (::GetClassInfoExW(inst, cls, &wc)) return true;
    wc.cbSize = sizeof(wc);
    wc.style = style;
    wc.lpfnWndProc = &Window::StaticProc;
    wc.hInstance = inst;
    wc.hCursor = ::LoadCursorW(nullptr, IDC_ARROW);
    wc.hIcon = ::LoadIconW(inst, MAKEINTRESOURCEW(1));
    wc.hIconSm = static_cast<HICON>(::LoadImageW(inst, MAKEINTRESOURCEW(1), IMAGE_ICON, ::GetSystemMetrics(SM_CXSMICON),
                                                 ::GetSystemMetrics(SM_CYSMICON), LR_SHARED));
    wc.lpszClassName = cls;
    return ::RegisterClassExW(&wc) != 0;
}

HWND Window::CreateTopLevel(const wchar_t* cls, const wchar_t* title, DWORD style, DWORD exStyle, POINT where) {
    // Created small and hidden at the target point, so GetDpiForWindow reports the target monitor's DPI;
    // the caller then lays out and sizes the window before showing it.
    return ::CreateWindowExW(exStyle, cls, title, style, where.x, where.y, 100, 100, nullptr, nullptr,
                             ::GetModuleHandleW(nullptr), this);
}

LRESULT CALLBACK Window::StaticProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    Window* self = nullptr;
    if (msg == WM_NCCREATE) {
        auto* cs = reinterpret_cast<CREATESTRUCTW*>(lp);
        self = static_cast<Window*>(cs->lpCreateParams);
        self->hwnd_ = hwnd;
        ::SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
        theme::ApplyToWindow(hwnd);
    } else {
        self = reinterpret_cast<Window*>(::GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    }
    if (!self) return ::DefWindowProcW(hwnd, msg, wp, lp);
    if (msg == WM_NCDESTROY) {
        LRESULT r = self->OnMessage(msg, wp, lp);
        ::SetWindowLongPtrW(hwnd, GWLP_USERDATA, 0);
        self->hwnd_ = nullptr;
        if (!self->silent_) App::Get().OnWindowClosed(self->kind_);
        return r;
    }
    return self->OnMessage(msg, wp, lp);
}

void Window::Activate() {
    if (!hwnd_) return;
    if (::IsIconic(hwnd_)) ::ShowWindow(hwnd_, SW_RESTORE);
    ::SetForegroundWindow(hwnd_);
}

void Window::DestroySilently() {
    if (!hwnd_) return;
    silent_ = true;
    ::DestroyWindow(hwnd_);
    silent_ = false;
}

void Window::SetClientSize(int width, int height) {
    RECT r{0, 0, width, height};
    const UINT dpi = ::GetDpiForWindow(hwnd_);
    ::AdjustWindowRectExForDpi(&r, static_cast<DWORD>(::GetWindowLongPtrW(hwnd_, GWL_STYLE)), FALSE,
                               static_cast<DWORD>(::GetWindowLongPtrW(hwnd_, GWL_EXSTYLE)), dpi);
    ::SetWindowPos(hwnd_, nullptr, 0, 0, r.right - r.left, r.bottom - r.top,
                   SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
}

POINT Window::InitialPoint(const WindowPos* saved) {
    POINT pt{};
    if (saved && saved->valid) {
        pt = {saved->x, saved->y};
        // A saved position on a monitor that no longer exists falls back to the cursor's monitor.
        if (::MonitorFromPoint(pt, MONITOR_DEFAULTTONULL)) return pt;
    }
    ::GetCursorPos(&pt);
    HMONITOR mon = ::MonitorFromPoint(pt, MONITOR_DEFAULTTONEAREST);
    MONITORINFO mi{};
    mi.cbSize = sizeof(mi);
    if (::GetMonitorInfoW(mon, &mi)) {
        pt.x = (mi.rcWork.left + mi.rcWork.right) / 2;
        pt.y = (mi.rcWork.top + mi.rcWork.bottom) / 2;
    }
    return pt;
}

void Window::FitToWorkArea(bool centre, const WindowPos* saved) {
    RECT wr{};
    ::GetWindowRect(hwnd_, &wr);
    const int w = wr.right - wr.left, h = wr.bottom - wr.top;
    HMONITOR mon = ::MonitorFromWindow(hwnd_, MONITOR_DEFAULTTONEAREST);
    MONITORINFO mi{};
    mi.cbSize = sizeof(mi);
    if (!::GetMonitorInfoW(mon, &mi)) return;
    const RECT& wa = mi.rcWork;
    int x = wr.left, y = wr.top;
    if (centre || !saved || !saved->valid) {
        x = wa.left + (wa.right - wa.left - w) / 2;
        y = wa.top + (wa.bottom - wa.top - h) / 2;
    }
    if (x + w > wa.right) x = wa.right - w;
    if (y + h > wa.bottom) y = wa.bottom - h;
    if (x < wa.left) x = wa.left;
    if (y < wa.top) y = wa.top;
    ::SetWindowPos(hwnd_, nullptr, x, y, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
}
