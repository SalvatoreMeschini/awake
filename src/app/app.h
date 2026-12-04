// Application controller: owns the state, wires the components together, runs the hidden window.
// (C) 2026 Salvatore Meschini. MIT License.
#pragma once

#include "util/win.h"
#include "app/status_text.h"
#include "app/tray_icon.h"
#include "core/mode.h"
#include "core/settings.h"
#include "system/conditions.h"
#include "system/keep_awake.h"
#include "system/settings_store.h"
#include "ui/settings/page.h"
#include "ui/window.h"
#include "util/handles.h"
#include "util/wstr.h"

#include <memory>

class SettingsWindow;
class AboutWindow;
class UntilWindow;

// Unique names shared by both instances (single-instance detection).
#define AWAKE_GUID L"{6B1F3C2E-8D4A-4E7B-9C51-2A7F0E3D9B84}"
constexpr const wchar_t* kMutexName = L"Local\\Awake-" AWAKE_GUID;
constexpr const wchar_t* kHiddenClass = L"Awake.Hidden." AWAKE_GUID;
constexpr const wchar_t* kShowSettingsMessage = L"Awake.ShowSettings";
// Window property on the hidden window: a non-zero value derived from the user's SID, so a second launch can tell its
// own user's copy from another user's copy in the same session (Run as different user).
constexpr const wchar_t* kUserProp = L"Awake.User";

// The value stored in kUserProp for the current user, or 0 if the user's SID cannot be read.
uintptr_t UserTag();

class App {
public:
    static App& Get();

    int Run(HINSTANCE inst, const wchar_t* cmdLine);

    const Settings& Config() const { return settings_; }
    const ModeMachine& Modes() const { return modes_; }
    const wchar_t* ExePath() const { return exePath_.c_str(); }
    const wchar_t* LanguagesDir() const { return langDir_.c_str(); }
    bool HasBattery() const { return cond_.HasBattery(); }

    // Settings "Save": applies everything live (language, theme, autostart, keep-awake engine, durations,
    // schedule and the Scheduled mode) and writes the INI. Returns false if the file could not be written;
    // the settings are applied anyway.
    bool ApplySettings(const SettingsDraft& draft);
    void SaveWindowPos(WindowKind kind, const WindowPos& pos);

    void ShowSettings(PageId page);
    void ShowSettings();  // keeps the current tab when Settings is already open
    void ShowAbout();
    void ShowUntil();
    void OnWindowClosed(WindowKind kind);
    // Active until 'utc' (UTC FILETIME), chosen as the time of day 'minuteOfDay' (remembered for the tray menu).
    // Returns false, changing nothing, when that time has already passed.
    bool StartUntil(uint64_t utc, int minuteOfDay);

private:
    App() = default;
    static App instance_;
    static LRESULT CALLBACK HiddenProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp);
    LRESULT OnMessage(UINT msg, WPARAM wp, LPARAM lp);

    bool CreateHiddenWindow();
    void Evaluate();
    Status CurrentStatus() const;
    void UpdateTray();
    void ShowWelcomeIfReady();
    void CreateIcons();
    void AddTrayIcon();
    // Makes Awake's icon visible on Windows 11 the first time Explorer registers it (see system/tray_promote.h).
    void PromoteTrayIcon();
    void ShowMenu(POINT pt);
    void OnModeChanged();
    // Copies the saved part of the mode (the persistent mode and the Active until target) into settings_.
    // Returns true when it changed.
    bool SyncModeSettings();
    void PersistMode();
    bool Save();
    void Shutdown();
    Window* RootWindow(HWND root) const;
    void ForEachWindow(void (*fn)(Window&));
    void OnThemeChanged();
    void EnsureUi();
#if defined(_DEBUG) || defined(AWAKE_SELFTEST)
    int RunSelfTest();
#endif

    HINSTANCE inst_ = nullptr;
    HWND hwnd_ = nullptr;
    WBuf<kMaxPath> exePath_, exeDir_, langDir_;
    SettingsStore store_;
    Settings settings_;
    ModeMachine modes_;
    KeepAwake keep_;
    Conditions cond_;
    TrayIcon tray_;
    UniqueIcon icons_[3];
    Effective eff_{};
    bool scheduleActive_ = false;
    bool hasNextTransition_ = false;
    SYSTEMTIME nextTransition_{};
    UINT msgTaskbarCreated_ = 0;
    UINT msgShowSettings_ = 0;
    int trayRetries_ = 0;
    int sessionRetries_ = 0;
    int promoteTries_ = 0;
    bool promoteDone_ = false;
    bool pendingWelcome_ = false;
    bool menuOpen_ = false;
    bool shutDown_ = false;
    bool uiReady_ = false;
    bool comReady_ = false;

    std::unique_ptr<SettingsWindow> settingsWnd_;
    std::unique_ptr<AboutWindow> aboutWnd_;
    std::unique_ptr<UntilWindow> untilWnd_;
};
