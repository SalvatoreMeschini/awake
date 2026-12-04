// Base class for the on-demand top-level windows (Settings, About, Active until).
// (C) 2026 Salvatore Meschini. MIT License.
#pragma once

#include "util/win.h"
#include "core/settings.h"

#include <cstdint>

enum class WindowKind : uint8_t { Settings, About, Until };

class Window {
public:
    explicit Window(WindowKind kind) : kind_(kind) {}
    virtual ~Window();
    Window(const Window&) = delete;
    Window& operator=(const Window&) = delete;

    HWND Hwnd() const { return hwnd_; }
    WindowKind Kind() const { return kind_; }
    // Restores and brings the window to the front.
    void Activate();
    // The palette changed (theme setting, system dark mode, high contrast).
    virtual void ApplyTheme() = 0;
    // The language changed: re-create the window (keeping unsaved state where it makes sense).
    virtual void Relocalize() = 0;
    // Called by the message loop before IsDialogMessage for messages aimed at this window or its children.
    // Return true when the message was handled (e.g. Ctrl+Tab shortcuts).
    virtual bool PreTranslate(MSG& msg) {
        (void)msg;
        return false;
    }

protected:
    // Registers 'cls' once (no-op if already registered).
    static bool RegisterWindowClass(const wchar_t* cls, UINT style = CS_HREDRAW | CS_VREDRAW);
    HWND CreateTopLevel(const wchar_t* cls, const wchar_t* title, DWORD style, DWORD exStyle, POINT where);
    virtual LRESULT OnMessage(UINT msg, WPARAM wp, LPARAM lp) = 0;
    // Destroys the window without telling the app it closed (used to re-create it).
    void DestroySilently();
    // Sets the size of the client area at the window's DPI, keeping the top-left corner.
    void SetClientSize(int width, int height);
    // Places the window: at a saved position clamped to its monitor's work area, else centred on the monitor
    // that holds the cursor.
    static POINT InitialPoint(const WindowPos* saved);
    void FitToWorkArea(bool centre, const WindowPos* saved);

    HWND hwnd_ = nullptr;

private:
    static LRESULT CALLBACK StaticProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp);
    WindowKind kind_;
    bool silent_ = false;
};
