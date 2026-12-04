// Application controller.
// (C) 2026 Salvatore Meschini. MIT License.
#include "app/app.h"

#include "app/tray_menu.h"
#include "core/i18n.h"
#include "core/schedule.h"
#include "system/autostart.h"
#include "system/tray_promote.h"
#include "ui/about_window.h"
#include "ui/led_icon.h"
#include "ui/planner.h"
#include "ui/settings/settings_window.h"
#include "ui/theme.h"
#include "ui/until_window.h"
#include "util/debug.h"

#include <commctrl.h>
#include <objbase.h>
#include <sddl.h>
#include <windowsx.h>

namespace {

constexpr UINT kMsgTray = WM_APP + 1;
constexpr UINT kMsgWindowClosed = WM_APP + 2;

constexpr UINT_PTR kTimerModeEnd = 1;
constexpr UINT_PTR kTimerSchedule = 2;
constexpr UINT_PTR kTimerTrayRetry = 3;
constexpr UINT_PTR kTimerSessionRetry = 4;
constexpr UINT_PTR kTimerTrayPromote = 5;
constexpr UINT_PTR kTimerScreenOff = 6;
constexpr int kSessionRetryMs = 5000;
constexpr int kSessionRetryMax = 60;  // about five minutes
constexpr int kTrayRetryMs = 2000;
constexpr int kTrayRetryMax = 60;      // about two minutes
constexpr int kPromoteFirstMs = 1000;  // Explorer registers a new icon shortly after it is added
constexpr int kPromoteRetryMs = 2000;
constexpr int kPromoteRetryMax = 15;  // about half a minute
constexpr ULONG kTimerTolerance = 1000;
// "Turn off the screen now" waits a moment: the mouse or key that picked the item would turn the screen back on.
constexpr UINT kScreenOffDelayMs = 1000;

void EnableEcoQoS() {
    PROCESS_POWER_THROTTLING_STATE state{};
    state.Version = PROCESS_POWER_THROTTLING_CURRENT_VERSION;
    state.ControlMask = PROCESS_POWER_THROTTLING_EXECUTION_SPEED;
    state.StateMask = PROCESS_POWER_THROTTLING_EXECUTION_SPEED;
    ::SetProcessInformation(::GetCurrentProcess(), ProcessPowerThrottling, &state, sizeof(state));
}

// True when 'arg' appears in the command line as a whole word.
bool HasArg(const wchar_t* cmd, const wchar_t* arg) {
    if (!cmd) return false;
    const size_t n = ::wcslen(arg);
    for (const wchar_t* p = cmd; *p; ++p) {
        if ((p == cmd || p[-1] == L' ' || p[-1] == L'\t' || p[-1] == L'"') && StartsWithI(p, {arg, n}) &&
            (p[n] == 0 || p[n] == L' ' || p[n] == L'\t' || p[n] == L'"'))
            return true;
    }
    return false;
}

UINT ClampTimer(uint64_t ms) {
    if (ms < USER_TIMER_MINIMUM) return USER_TIMER_MINIMUM;
    if (ms > 0x7FFFFFFF) return 0x7FFFFFFF;
    return static_cast<UINT>(ms);
}

}  // namespace

uintptr_t UserTag() {
    UniqueKernelHandle token;
    if (!::OpenProcessToken(::GetCurrentProcess(), TOKEN_QUERY, token.Put())) return 0;
    alignas(TOKEN_USER) BYTE info[sizeof(TOKEN_USER) + SECURITY_MAX_SID_SIZE];
    DWORD size = 0;
    if (!::GetTokenInformation(token.Get(), TokenUser, info, sizeof(info), &size)) return 0;
    PWSTR sid = nullptr;
    if (!::ConvertSidToStringSidW(reinterpret_cast<TOKEN_USER*>(info)->User.Sid, &sid) || !sid) return 0;
    uint64_t hash = 14695981039346656037ull;  // FNV-1a over the SID string ("S-1-5-21-...")
    for (const wchar_t* p = sid; *p; ++p) hash = (hash ^ static_cast<uint64_t>(*p)) * 1099511628211ull;
    ::LocalFree(sid);
    return static_cast<uintptr_t>(hash) | 1;  // never 0, which means "no property"
}

// A class-static instance rather than a function-local static: GCC 16 LTO hits an internal compiler error on the
// latter here, and the app has no static-initialisation-order dependencies.
App App::instance_;

App& App::Get() { return instance_; }

int App::Run(HINSTANCE inst, const wchar_t* cmdLine) {
    inst_ = inst;
    const bool autostartLaunch = HasArg(cmdLine, L"--autostart");
    const bool openSettings = HasArg(cmdLine, L"--settings");

    EnableEcoQoS();

    // Paths.
    const DWORD n = ::GetModuleFileNameW(nullptr, exePath_.data(), static_cast<DWORD>(exePath_.capacity()));
    if (n == 0 || n >= exePath_.capacity()) return 1;
    exePath_.SyncLength();
    const std::wstring_view exe = exePath_.view();
    const size_t slash = exe.rfind(L'\\');
    exeDir_.Assign(slash == std::wstring_view::npos ? std::wstring_view(L".") : exe.substr(0, slash));
    langDir_.Assign(exeDir_).Append(L"\\languages");

    // Settings and language.
    store_.Init(exeDir_.c_str());
    settings_.week = schedule::DefaultWeek(schedule::UserWorkDays());  // first run, or no schedule in the file
    const SettingsStore::LoadResult loaded = store_.Load(settings_);
    // An unreadable file is not a first run: the store then refuses to save, so the user's file is never replaced
    // with defaults.
    const bool firstRun = loaded == SettingsStore::LoadResult::Missing ||
                          (loaded == SettingsStore::LoadResult::Loaded && !settings_.firstRunDone);
    if (!settings_.language[0])
        i18n::DetectInitial(langDir_.c_str(), settings_.language, std::size(settings_.language));
    if (!i18n::Load(langDir_.c_str(), settings_.language))
        AWAKE_LOG(L"language '%s' not available", settings_.language);
    ::SetProcessDefaultLayout(i18n::IsRtl() ? LAYOUT_RTL : 0);

    theme::Init();
    theme::SetPreference(settings_.theme);

    // A running Active until carries on after a restart while its time is still ahead.
    modes_.Restore(settings_.mode, settings_.activeUntil, until::NowUtc());
    SyncModeSettings();
    if (!CreateHiddenWindow()) return 1;

    cond_.Init(hwnd_);
    if (!cond_.SessionRegistered()) ::SetTimer(hwnd_, kTimerSessionRetry, kSessionRetryMs, nullptr);
    keep_.Init(hwnd_);
    keep_.SetReason(i18n::Tr(S::PowerReason));
    keep_.Configure(settings_.method, settings_.key, settings_.fullKeyPress, settings_.idleSeconds);
    autostart::RepairPath(exePath_.c_str());

    tray_.Init(hwnd_, kMsgTray);
    CreateIcons();
    Evaluate();
    AddTrayIcon();

#if defined(_DEBUG) || defined(AWAKE_SELFTEST)
    if (HasArg(cmdLine, L"--selftest")) {
        // Test copies leave the user's notification area settings alone.
        ::KillTimer(hwnd_, kTimerTrayPromote);
        promoteDone_ = true;
        const int rc = RunSelfTest();
        Shutdown();
        return rc;
    }
#endif

    if (firstRun) {
        settings_.firstRunDone = true;
        // Shown once the icon exists (Explorer may not be ready yet at sign-in).
        pendingWelcome_ = !autostartLaunch;
        ShowWelcomeIfReady();
        Save();
    }
    if (openSettings) ShowSettings(PageId::General);

    MSG msg;
    while (::GetMessageW(&msg, nullptr, 0, 0) > 0) {
        HWND root = msg.hwnd ? ::GetAncestor(msg.hwnd, GA_ROOT) : nullptr;
        if (Window* w = root ? RootWindow(root) : nullptr) {
            if (w->PreTranslate(msg) || ::IsDialogMessageW(root, &msg)) continue;
        }
        ::TranslateMessage(&msg);
        ::DispatchMessageW(&msg);
    }
    Shutdown();
    return static_cast<int>(msg.wParam);
}

bool App::CreateHiddenWindow() {
    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    wc.lpfnWndProc = &App::HiddenProc;
    wc.hInstance = inst_;
    wc.lpszClassName = kHiddenClass;
    if (!::RegisterClassExW(&wc)) return false;
    msgTaskbarCreated_ = ::RegisterWindowMessageW(L"TaskbarCreated");
    msgShowSettings_ = ::RegisterWindowMessageW(kShowSettingsMessage);
    // A hidden top-level window (not message-only) so that the TaskbarCreated broadcast reaches it.
    hwnd_ = ::CreateWindowExW(WS_EX_TOOLWINDOW, kHiddenClass, L"Awake", WS_POPUP, 0, 0, 0, 0, nullptr, nullptr, inst_,
                              nullptr);
    if (!hwnd_) return false;
    if (const uintptr_t tag = UserTag()) ::SetPropW(hwnd_, kUserProp, reinterpret_cast<HANDLE>(tag));
    // Let the second instance's message, the Explorer broadcast and the tray callbacks through UIPI filtering
    // (they come from medium-integrity processes when Awake runs elevated).
    ::ChangeWindowMessageFilterEx(hwnd_, msgTaskbarCreated_, MSGFLT_ALLOW, nullptr);
    ::ChangeWindowMessageFilterEx(hwnd_, msgShowSettings_, MSGFLT_ALLOW, nullptr);
    ::ChangeWindowMessageFilterEx(hwnd_, kMsgTray, MSGFLT_ALLOW, nullptr);
    return true;
}

void App::Shutdown() {
    if (shutDown_) return;
    shutDown_ = true;
    settingsWnd_.reset();
    aboutWnd_.reset();
    untilWnd_.reset();
    tray_.Remove();
    keep_.Shutdown();
    cond_.Shutdown();
    if (hwnd_) {
        ::KillTimer(hwnd_, kTimerModeEnd);
        ::KillTimer(hwnd_, kTimerSchedule);
        ::KillTimer(hwnd_, kTimerTrayRetry);
        ::KillTimer(hwnd_, kTimerSessionRetry);
        ::KillTimer(hwnd_, kTimerTrayPromote);
        ::KillTimer(hwnd_, kTimerScreenOff);
    }
    SyncModeSettings();
    Save();
    if (hwnd_) {
        HWND h = hwnd_;
        hwnd_ = nullptr;  // HiddenProc ignores messages from here on
        ::RemovePropW(h, kUserProp);
        ::DestroyWindow(h);
    }
    for (auto& i : icons_) i.Reset();
    Planner::ReleaseShared();
    if (comReady_) {
        ::CoUninitialize();
        comReady_ = false;
    }
}

bool App::Save() {
    if (!store_.Save(settings_)) {
        AWAKE_LOG(L"saving settings to %s failed", store_.Path());
        return false;
    }
    return true;
}

LRESULT CALLBACK App::HiddenProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    App& app = Get();
    if (app.hwnd_ == nullptr || app.hwnd_ != hwnd) return ::DefWindowProcW(hwnd, msg, wp, lp);
    return app.OnMessage(msg, wp, lp);
}

LRESULT App::OnMessage(UINT msg, WPARAM wp, LPARAM lp) {
    if (msg == msgTaskbarCreated_ && msg != 0) {
        // Explorer restarted: our icon is gone. The DPI may have changed too.
        tray_.MarkLost();
        CreateIcons();
        trayRetries_ = 0;
        AddTrayIcon();
        return 0;
    }
    if (msg == msgShowSettings_ && msg != 0) {
        ShowSettings();
        return 0;
    }
    switch (msg) {
    case kMsgTray:
        switch (LOWORD(lp)) {
        case WM_CONTEXTMENU:
        case NIN_SELECT:
        case NIN_KEYSELECT: ShowMenu({GET_X_LPARAM(wp), GET_Y_LPARAM(wp)}); break;
        case WM_MOUSEMOVE: UpdateTray(); break;  // keeps the remaining time in the tooltip current
        default: break;
        }
        return 0;
    case kMsgWindowClosed:
        switch (static_cast<WindowKind>(wp)) {
        case WindowKind::Settings:
            if (settingsWnd_ && !settingsWnd_->Hwnd()) settingsWnd_.reset();
            break;
        case WindowKind::About:
            if (aboutWnd_ && !aboutWnd_->Hwnd()) aboutWnd_.reset();
            break;
        case WindowKind::Until:
            if (untilWnd_ && !untilWnd_->Hwnd()) untilWnd_.reset();
            break;
        }
        return 0;
    case WM_TIMER:
        if (keep_.OnTimer(wp)) return 0;
        if (wp == kTimerModeEnd || wp == kTimerSchedule) {
            Evaluate();
        } else if (wp == kTimerTrayRetry) {
            ::KillTimer(hwnd_, kTimerTrayRetry);
            AddTrayIcon();
        } else if (wp == kTimerTrayPromote) {
            PromoteTrayIcon();
        } else if (wp == kTimerScreenOff) {
            ::KillTimer(hwnd_, kTimerScreenOff);
            // 2 = off. Any input turns the screen back on, as after the Windows timeout.
            ::DefWindowProcW(hwnd_, WM_SYSCOMMAND, SC_MONITORPOWER, 2);
        } else if (wp == kTimerSessionRetry) {
            if (cond_.RetrySessionRegistration() || ++sessionRetries_ >= kSessionRetryMax) {
                ::KillTimer(hwnd_, kTimerSessionRetry);
                Evaluate();
            }
        }
        return 0;
    case WM_POWERBROADCAST:
        if (wp == PBT_APMRESUMEAUTOMATIC || wp == PBT_APMRESUMESUSPEND) {
            // A timer may have expired while the PC was asleep. An automatic resume alone means nobody is there
            // (a maintenance or update wake): the engine stays idle so that the PC can go back to sleep, until
            // PBT_APMRESUMESUSPEND reports a user.
            cond_.RefreshPower();
            keep_.OnResume(wp == PBT_APMRESUMESUSPEND);
            Evaluate();
        } else if (wp == PBT_POWERSETTINGCHANGE) {
            if (cond_.OnPowerSettingChange(reinterpret_cast<const POWERBROADCAST_SETTING*>(lp))) Evaluate();
        } else if (wp == PBT_APMPOWERSTATUSCHANGE) {
            if (cond_.RefreshPower()) Evaluate();
        }
        return TRUE;
    case WM_WTSSESSION_CHANGE:
        if (wp == WTS_SESSION_UNLOCK || wp == WTS_SESSION_LOGON) keep_.UserPresent();
        if (cond_.OnSessionChange(wp)) Evaluate();
        return 0;
    case WM_TIMECHANGE: Evaluate(); return 0;
    case WM_SETTINGCHANGE:
        if ((lp && EqualsI(reinterpret_cast<const wchar_t*>(lp), L"ImmersiveColorSet")) || wp == SPI_SETHIGHCONTRAST) {
            if (theme::Refresh()) OnThemeChanged();
        }
        return 0;
    case WM_DWMCOLORIZATIONCOLORCHANGED:
    case WM_SYSCOLORCHANGE:
        if (theme::Refresh()) OnThemeChanged();
        return 0;
    case WM_DISPLAYCHANGE:
    case WM_DPICHANGED:
        CreateIcons();
        UpdateTray();
        return 0;
    case WM_CLOSE:
        // Another program asked Awake to close (taskkill without /f, for example): exit as the Exit menu item does.
        // Left to DefWindowProc, the hidden window would be destroyed while the process kept running without it.
        ::PostQuitMessage(0);
        return 0;
    case WM_QUERYENDSESSION: return TRUE;
    case WM_ENDSESSION:
        if (wp) {
            // The session may end right after this returns: save now and release what Windows sees, but leave
            // the teardown to the message loop (this can arrive inside a modal loop owned by a window). If the
            // session does not end after all (Restart Manager), the posted quit still closes Awake cleanly.
            SyncModeSettings();
            Save();
            keep_.Shutdown();
            tray_.Remove();
            ::PostQuitMessage(0);
        }
        return 0;
    default: break;
    }
    return ::DefWindowProcW(hwnd_, msg, wp, lp);
}

void App::CreateIcons() {
    const UINT dpi = ::GetDpiForSystem();
    const int size = ::GetSystemMetricsForDpi(SM_CXSMICON, dpi);
    for (int i = 0; i < 3; ++i) {
        // Keep the old icon until the new one exists: the tray may still be showing it.
        UniqueIcon icon(led::CreateIcon(static_cast<Led>(i), size));
        if (icon) icons_[i] = std::move(icon);
    }
}

void App::AddTrayIcon() {
    wchar_t tip[128];
    status::Tooltip(CurrentStatus(), tip, std::size(tip));
    if (tray_.Add(icons_[static_cast<int>(eff_.led)].Get(), tip)) {
        trayRetries_ = 0;
        if (!promoteDone_) ::SetTimer(hwnd_, kTimerTrayPromote, kPromoteFirstMs, nullptr);
        ShowWelcomeIfReady();
        return;
    }
    // Explorer is not ready yet (early at sign-in): retry for about two minutes.
    if (++trayRetries_ <= kTrayRetryMax) ::SetTimer(hwnd_, kTimerTrayRetry, kTrayRetryMs, nullptr);
}

void App::PromoteTrayIcon() {
    ::KillTimer(hwnd_, kTimerTrayPromote);
    if (promoteDone_ || !tray_.Added()) return;  // AddTrayIcon starts the timer again once the icon is back
    // Windows 11 hides new icons behind the ^ arrow. Show Awake's next to the clock, unless the user already chose
    // (then the IsPromoted value exists and is left alone).
    const traypromote::Result r = traypromote::PromoteOwn();
    if (r == traypromote::Result::NotFound && ++promoteTries_ < kPromoteRetryMax) {
        ::SetTimer(hwnd_, kTimerTrayPromote, kPromoteRetryMs, nullptr);
        return;
    }
    promoteDone_ = true;
    if (r == traypromote::Result::Promoted) {
        // Current builds of Explorer apply the change at once. Adding the icon again makes older ones read it too,
        // without restarting Awake (which would lose a running timer).
        tray_.Remove();
        AddTrayIcon();
    }
    ShowWelcomeIfReady();
}

void App::Evaluate() {
    if (!hwnd_) return;
    const uint64_t now = ::GetTickCount64();
    const uint64_t utcNow = until::NowUtc();
    const bool ended = modes_.Update(now);
    if (modes_.UpdateUntil(utcNow) || ended) OnModeChanged();

    SYSTEMTIME local{};
    ::GetLocalTime(&local);
    scheduleActive_ = schedule::IsActiveAt(settings_.week, local);

    EffectiveInput in;
    in.mode = modes_.Current();
    in.scheduleActiveNow = scheduleActive_;
    in.pauseWhenLocked = settings_.pauseWhenLocked;
    in.locked = cond_.Locked();
    in.onlyOnAc = settings_.onlyOnAc;
    in.onBattery = cond_.OnBattery();
    eff_ = ::Evaluate(in);
    keep_.Apply(eff_.keepAwake, cond_.Locked());

    // One timer for the end of a timed mode. Active until follows the wall clock: a clock change (WM_TIMECHANGE)
    // or a resume evaluates again, and a target more than 24 days away re-arms when the clamped timer fires.
    if (modes_.Current() == Mode::ActiveUntil)
        ::SetCoalescableTimer(hwnd_, kTimerModeEnd, ClampTimer(modes_.RemainingUntilMs(utcNow)), nullptr,
                              kTimerTolerance);
    else if (IsTimed(modes_.Current()))
        ::SetCoalescableTimer(hwnd_, kTimerModeEnd, ClampTimer(modes_.RemainingMs(now)), nullptr, kTimerTolerance);
    else ::KillTimer(hwnd_, kTimerModeEnd);

    // One timer for the next schedule transition (never polled).
    hasNextTransition_ = schedule::NextTransition(settings_.week, local, nextTransition_);
    if (modes_.Current() == Mode::Scheduled && hasNextTransition_) {
        FILETIME nowUtc{};
        ::GetSystemTimeAsFileTime(&nowUtc);
        int64_t ms = schedule::MsUntilLocal(nowUtc, nextTransition_, nullptr);
        ms += 500;  // land just after the boundary
        if (ms < 1000) ms = 1000;
        ::SetCoalescableTimer(hwnd_, kTimerSchedule, ClampTimer(static_cast<uint64_t>(ms)), nullptr, kTimerTolerance);
    } else {
        ::KillTimer(hwnd_, kTimerSchedule);
    }
    UpdateTray();
}

Status App::CurrentStatus() const {
    Status s;
    s.mode = modes_.Current();
    s.effective = eff_;
    s.scheduleActive = scheduleActive_;
    s.hasNextTransition = hasNextTransition_;
    s.nextTransition = nextTransition_;
    s.remainingMs =
        s.mode == Mode::ActiveUntil ? modes_.RemainingUntilMs(until::NowUtc()) : modes_.RemainingMs(::GetTickCount64());
    s.timedMinutes = modes_.TimedMinutes();
    s.untilUtc = modes_.UntilUtc();
    return s;
}

bool App::SyncModeSettings() {
    const Mode m = modes_.Persistent();
    const uint64_t until = modes_.UntilUtc();
    if (settings_.mode == m && settings_.activeUntil == until) return false;
    settings_.mode = m;
    settings_.activeUntil = until;
    return true;
}

void App::PersistMode() {
    if (SyncModeSettings()) Save();
}

void App::OnModeChanged() {
    PersistMode();
    if (settingsWnd_ && settingsWnd_->Hwnd()) settingsWnd_->OnModeChanged();
}

void App::UpdateTray() {
    wchar_t tip[128];
    status::Tooltip(CurrentStatus(), tip, std::size(tip));
    if (!tray_.Update(icons_[static_cast<int>(eff_.led)].Get(), tip) && hwnd_) {
        // The shell rejected the change (Explorer busy or restarting): add the icon again shortly.
        trayRetries_ = 0;
        ::SetTimer(hwnd_, kTimerTrayRetry, kTrayRetryMs, nullptr);
    }
}

void App::ShowWelcomeIfReady() {
    // Waits for PromoteTrayIcon: adding the icon again would take the notification away with it.
    if (!pendingWelcome_ || !promoteDone_ || !tray_.Added()) return;
    pendingWelcome_ = false;
    tray_.ShowNotification(i18n::Tr(S::NotifyFirstRunTitle), i18n::Tr(S::NotifyFirstRunText));
}

void App::ShowMenu(POINT pt) {
    if (menuOpen_) return;  // NIN_KEYSELECT can arrive twice for one key press
    Evaluate();             // the menu shows fresh state
    menuOpen_ = true;
    const Status shown = CurrentStatus();
    const traymenu::Choice c =
        traymenu::Show(hwnd_, pt, shown, settings_.durations, settings_.recentUntil, !UsesInput(settings_.method));
    menuOpen_ = false;
    if (!hwnd_) return;  // the session ended while the menu was open

    using K = traymenu::Choice::Kind;
    // The menu is modal: a timed mode can end while it is open. Clicking the item that was shown ticked means
    // "cancel"; if the timer already ended there is nothing left to cancel (and starting it again would be wrong).
    const bool timedChoice = c.kind == K::ActiveFor || c.kind == K::InactiveFor;
    const Mode chosen = c.kind == K::ActiveFor ? Mode::ActiveFor : Mode::InactiveFor;
    if (timedChoice && shown.mode == chosen && shown.timedMinutes == c.minutes && modes_.Current() != chosen) return;
    // The same for the ticked Active until: if it ended (or changed) while the menu was open, leave things alone.
    if (c.kind == K::UntilCancel && modes_.UntilUtc() != shown.untilUtc) return;
    bool changed = false;
    switch (c.kind) {
    case K::None: break;
    case K::Active: changed = modes_.ClickActive(); break;
    case K::FollowSchedule: changed = modes_.ClickFollowSchedule(); break;
    case K::ActiveFor: changed = modes_.ClickTimed(Mode::ActiveFor, c.minutes, ::GetTickCount64()); break;
    case K::InactiveFor: changed = modes_.ClickTimed(Mode::InactiveFor, c.minutes, ::GetTickCount64()); break;
    case K::UntilRecent: StartUntil(c.utc, static_cast<int>(c.minutes)); break;
    case K::UntilCancel: changed = modes_.CancelTimed(); break;
    case K::UntilChoose: ShowUntil(); break;
    case K::ScreenOff: ::SetTimer(hwnd_, kTimerScreenOff, kScreenOffDelayMs, nullptr); break;
    case K::EditSchedule: ShowSettings(PageId::Schedule); break;
    case K::Settings: ShowSettings(); break;
    case K::About: ShowAbout(); break;
    case K::Exit: ::PostQuitMessage(0); break;
    }
    if (changed) {
        OnModeChanged();
        Evaluate();
    }
}

Window* App::RootWindow(HWND root) const {
    if (settingsWnd_ && settingsWnd_->Hwnd() == root) return settingsWnd_.get();
    if (aboutWnd_ && aboutWnd_->Hwnd() == root) return aboutWnd_.get();
    if (untilWnd_ && untilWnd_->Hwnd() == root) return untilWnd_.get();
    return nullptr;
}

void App::ForEachWindow(void (*fn)(Window&)) {
    if (settingsWnd_ && settingsWnd_->Hwnd()) fn(*settingsWnd_);
    if (aboutWnd_ && aboutWnd_->Hwnd()) fn(*aboutWnd_);
    if (untilWnd_ && untilWnd_->Hwnd()) fn(*untilWnd_);
}

void App::OnThemeChanged() {
    ForEachWindow([](Window& w) { w.ApplyTheme(); });
}

void App::EnsureUi() {
    // Loaded on first use rather than at startup: with no window open the process stays small.
    if (uiReady_) return;
    uiReady_ = true;
    INITCOMMONCONTROLSEX icc{sizeof(icc), ICC_STANDARD_CLASSES | ICC_WIN95_CLASSES | ICC_UPDOWN_CLASS};
    ::InitCommonControlsEx(&icc);
    comReady_ = SUCCEEDED(::CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE));
}

void App::ShowSettings() {
    if (settingsWnd_ && settingsWnd_->Hwnd()) {
        settingsWnd_->Activate();
        return;
    }
    ShowSettings(PageId::General);
}

void App::ShowSettings(PageId page) {
    EnsureUi();
    if (settingsWnd_ && settingsWnd_->Hwnd()) {
        settingsWnd_->SelectPage(page, true);
        settingsWnd_->Activate();
        return;
    }
    settingsWnd_ = std::make_unique<SettingsWindow>();
    if (!settingsWnd_->Create(page)) settingsWnd_.reset();
}

void App::ShowAbout() {
    EnsureUi();
    if (aboutWnd_ && aboutWnd_->Hwnd()) {
        aboutWnd_->Activate();
        return;
    }
    aboutWnd_ = std::make_unique<AboutWindow>();
    if (!aboutWnd_->Create()) aboutWnd_.reset();
}

void App::ShowUntil() {
    EnsureUi();
    if (untilWnd_ && untilWnd_->Hwnd()) {
        untilWnd_->Activate();
        return;
    }
    untilWnd_ = std::make_unique<UntilWindow>();
    if (!untilWnd_->Create()) untilWnd_.reset();
}

bool App::StartUntil(uint64_t utc, int minuteOfDay) {
    if (!modes_.StartUntil(utc, until::NowUtc())) return false;
    until::Remember(settings_.recentUntil, minuteOfDay);
    SyncModeSettings();
    Save();
    if (settingsWnd_ && settingsWnd_->Hwnd()) settingsWnd_->OnModeChanged();
    Evaluate();
    return true;
}

void App::OnWindowClosed(WindowKind kind) {
    // Deleting the object must wait until its window procedure has returned.
    if (hwnd_) ::PostMessageW(hwnd_, kMsgWindowClosed, static_cast<WPARAM>(kind), 0);
}

void App::SaveWindowPos(WindowKind kind, const WindowPos& pos) {
    if (kind != WindowKind::Settings) return;
    settings_.settingsPos = pos;
    if (!shutDown_) Save();
}

bool App::ApplySettings(const SettingsDraft& d) {
    const Settings& e = d.settings;
    const bool langChanged = !EqualsI(e.language, settings_.language);
    const bool themeChanged = e.theme != settings_.theme;

    CopyStr(settings_.language, std::size(settings_.language), e.language);
    settings_.theme = e.theme;
    settings_.method = e.method;
    settings_.key = e.key;
    settings_.fullKeyPress = e.fullKeyPress;
    settings_.idleSeconds = e.idleSeconds;
    settings_.pauseWhenLocked = e.pauseWhenLocked;
    settings_.onlyOnAc = e.onlyOnAc;
    settings_.durations = e.durations;
    settings_.week = e.week;

    if (d.autostart != autostart::IsEnabled()) autostart::Enable(exePath_.c_str(), d.autostart);
    if (themeChanged && theme::SetPreference(settings_.theme)) OnThemeChanged();
    if (langChanged) {
        i18n::Load(langDir_.c_str(), settings_.language);
        ::SetProcessDefaultLayout(i18n::IsRtl() ? LAYOUT_RTL : 0);
        keep_.SetReason(i18n::Tr(S::PowerReason));
        // The Settings window closes after Save; About is re-created in the new language.
        if (aboutWnd_ && aboutWnd_->Hwnd()) aboutWnd_->Relocalize();
        if (untilWnd_ && untilWnd_->Hwnd()) untilWnd_->Relocalize();
    }
    keep_.Configure(settings_.method, settings_.key, settings_.fullKeyPress, settings_.idleSeconds);
    modes_.SetFollowSchedule(d.follow);
    SyncModeSettings();
    Evaluate();
    return Save();
}

#if defined(_DEBUG) || defined(AWAKE_SELFTEST)
#include <psapi.h>

namespace {

void Pump() {
    MSG msg;
    while (::PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
        ::TranslateMessage(&msg);
        ::DispatchMessageW(&msg);
    }
}

struct Counts {
    DWORD gdi, user, handles;
    size_t privateKb;
};

Counts Measure() {
    Counts c{};
    c.gdi = ::GetGuiResources(::GetCurrentProcess(), GR_GDIOBJECTS);
    c.user = ::GetGuiResources(::GetCurrentProcess(), GR_USEROBJECTS);
    ::GetProcessHandleCount(::GetCurrentProcess(), &c.handles);
    PROCESS_MEMORY_COUNTERS_EX pmc{};
    pmc.cb = sizeof(pmc);
    if (::K32GetProcessMemoryInfo(::GetCurrentProcess(), reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&pmc), sizeof(pmc)))
        c.privateKb = pmc.PrivateUsage / 1024;
    return c;
}

void Report(const wchar_t* text) {
    ::OutputDebugStringW(text);
    HANDLE out = ::GetStdHandle(STD_OUTPUT_HANDLE);
    if (!out || out == INVALID_HANDLE_VALUE) {
        if (!::AttachConsole(ATTACH_PARENT_PROCESS)) return;
        out = ::GetStdHandle(STD_OUTPUT_HANDLE);
        if (!out || out == INVALID_HANDLE_VALUE) return;
    }
    DWORD written = 0;
    const DWORD len = static_cast<DWORD>(::wcslen(text));
    if (::GetFileType(out) == FILE_TYPE_CHAR) {
        ::WriteConsoleW(out, text, len, &written, nullptr);
    } else {
        char ascii[512];  // the report is ASCII
        DWORD k = 0;
        for (; k < len && k < sizeof(ascii); ++k) ascii[k] = static_cast<char>(text[k] < 128 ? text[k] : '?');
        ::WriteFile(out, ascii, k, &written, nullptr);
    }
}

}  // namespace

int App::RunSelfTest() {
    // AWAKE_SELFTEST_MASK (diagnostics): bit n = show Settings page n, bit 8 = open Settings at all,
    // bit 9 = open About, bit 10 = open Active until. Default: everything.
    DWORD mask = 0x7FF;
    wchar_t env[16];
    if (::GetEnvironmentVariableW(L"AWAKE_SELFTEST_MASK", env, 16)) {
        uint32_t v = 0;
        if (ParseHex(env, 0xFFFF, v)) mask = v;
    }
    // AWAKE_SELFTEST_CYCLES (diagnostics): measured cycles, default 200.
    uint32_t cycles = 200;
    if (::GetEnvironmentVariableW(L"AWAKE_SELFTEST_CYCLES", env, 16)) {
        uint32_t v = 0;
        if (ParseUInt(env, 100000, v) && v > 0) cycles = v;
    }
    auto cycle = [this, mask]() {
        if (mask & 0x100) {
            ShowSettings(PageId::General);
            Pump();
            if (settingsWnd_ && settingsWnd_->Hwnd()) {
                // Show the pages (the Schedule page creates the planner's Direct2D resources on its first paint).
                for (int p = 0; p < kPageCount; ++p) {
                    if (!(mask & (1u << p))) continue;
                    settingsWnd_->SelectPage(static_cast<PageId>(p));
                    ::UpdateWindow(settingsWnd_->Hwnd());
                    Pump();
                }
                ::DestroyWindow(settingsWnd_->Hwnd());
            }
            Pump();
        }
        if (mask & 0x200) {
            ShowAbout();
            Pump();
            if (aboutWnd_ && aboutWnd_->Hwnd()) ::DestroyWindow(aboutWnd_->Hwnd());
            Pump();
        }
        if (mask & 0x400) {
            ShowUntil();
            Pump();
            if (untilWnd_ && untilWnd_->Hwnd()) ::DestroyWindow(untilWnd_->Hwnd());
            Pump();
        }
    };
    // Warm up: the first cycles load DLLs and fill system caches.
    for (int i = 0; i < 20; ++i) cycle();
    const Counts before = Measure();
    for (uint32_t i = 0; i < cycles; ++i) cycle();
    const Counts after = Measure();
    // A leak in any window grows by at least one object per cycle (200+). The system itself sometimes creates or
    // frees a single cached object (IME, tooltip shadow, theme data), so allow that much noise. Private memory may
    // move by a few hundred KB as heaps settle; a per-cycle leak of even 1 KB would add 200 KB.
    constexpr DWORD kNoise = 2;
#if defined(AWAKE_ASAN)
    // AddressSanitizer keeps freed memory in quarantine (up to 256 MB), so private memory says nothing here.
    const bool memoryOk = true;
#else
    const bool memoryOk = after.privateKb <= before.privateKb + 512 * cycles / 200;
#endif
    const bool ok = after.gdi <= before.gdi + kNoise && after.user <= before.user + kNoise &&
                    after.handles <= before.handles + 2 * kNoise && memoryOk;
    WBuf<320> msg;
    msg.Assign(L"Awake self-test: GDI ").AppendUInt(before.gdi).Append(L" -> ").AppendUInt(after.gdi);
    msg.Append(L", USER ").AppendUInt(before.user).Append(L" -> ").AppendUInt(after.user);
    msg.Append(L", handles ").AppendUInt(before.handles).Append(L" -> ").AppendUInt(after.handles);
    msg.Append(L", private KB ").AppendUInt(before.privateKb).Append(L" -> ").AppendUInt(after.privateKb);
    msg.Append(ok ? L": PASS\r\n" : L": FAIL\r\n");
    Report(msg.c_str());
    return ok ? 0 : 3;
}
#endif
