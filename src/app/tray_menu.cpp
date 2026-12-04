// Tray menu.
// (C) 2026 Salvatore Meschini. MIT License.
#include "app/tray_menu.h"

#include "core/i18n.h"
#include "ui/controls.h"
#include "ui/theme.h"
#include "util/handles.h"
#include "util/wstr.h"

namespace traymenu {

namespace {

enum : UINT {
    kCmdActive = 100,
    kCmdFollowSchedule,
    kCmdEditSchedule,
    kCmdSettings,
    kCmdAbout,
    kCmdExit,
    kCmdScreenOff,
    kCmdUntilCancel,
    kCmdUntilChoose,
    kCmdActiveForFirst = 200,
    kCmdInactiveForFirst = 300,
    kCmdUntilRecentFirst = 400,
};
static_assert(kCmdActiveForFirst + durations::kMaxCount <= kCmdInactiveForFirst, "command ranges overlap");
static_assert(kCmdInactiveForFirst + durations::kMaxCount <= kCmdUntilRecentFirst, "command ranges overlap");

// Menu icons (Segoe Fluent Icons / MDL2 Assets code points).
constexpr wchar_t kIconActive = 0xEC32;       // coffee cup: stay awake
constexpr wchar_t kIconScheduled = 0xE787;    // calendar
constexpr wchar_t kIconFollow = 0xEC92;       // calendar with a clock
constexpr wchar_t kIconEdit = 0xE70F;         // pencil
constexpr wchar_t kIconActiveFor = 0xE916;    // stopwatch
constexpr wchar_t kIconActiveUntil = 0xE823;  // clock
constexpr wchar_t kIconInactiveFor = 0xE708;  // moon: let it sleep
constexpr wchar_t kIconScreenOff = 0xE7F4;    // monitor
constexpr wchar_t kIconSettings = 0xE713;     // gear
constexpr wchar_t kIconAbout = 0xE946;        // info
constexpr wchar_t kIconExit = 0xE711;         // cross

// The bitmaps of one menu. The menu does not own item bitmaps, so they live until TrackPopupMenuEx has returned.
class MenuIcons {
public:
    explicit MenuIcons(UINT dpi) : dpi_(dpi) {}
    // A checked item's icon sits on a highlight: Windows draws no check mark next to an item bitmap.
    HBITMAP Get(wchar_t glyph, bool checked = false) {
        if (count_ >= kMax) return nullptr;
        bitmaps_[count_].Reset(ui::CreateMenuIcon(glyph, dpi_, checked));
        return bitmaps_[count_++].Get();
    }

private:
    static constexpr int kMax = 12;
    UINT dpi_;
    UniqueBitmap bitmaps_[kMax];
    int count_ = 0;
};

void AppendItem(HMENU menu, UINT id, const wchar_t* text, bool checked, bool radio, HBITMAP icon = nullptr,
                HMENU sub = nullptr) {
    MENUITEMINFOW mii{};
    mii.cbSize = sizeof(mii);
    mii.fMask = MIIM_FTYPE | MIIM_STATE | MIIM_ID | MIIM_STRING | (sub ? MIIM_SUBMENU : 0u);
    if (icon) {
        mii.fMask |= MIIM_BITMAP;
        mii.hbmpItem = icon;
    }
    mii.fType = MFT_STRING | (radio ? MFT_RADIOCHECK : 0u) | (i18n::IsRtl() ? MFT_RIGHTORDER : 0u);
    mii.fState = checked ? MFS_CHECKED : MFS_UNCHECKED;
    mii.wID = id;
    mii.hSubMenu = sub;
    mii.dwTypeData = const_cast<wchar_t*>(text);
    ::InsertMenuItemW(menu, static_cast<UINT>(::GetMenuItemCount(menu)), TRUE, &mii);
}

void AppendSeparator(HMENU menu) {
    MENUITEMINFOW mii{};
    mii.cbSize = sizeof(mii);
    mii.fMask = MIIM_FTYPE;
    mii.fType = MFT_SEPARATOR | (i18n::IsRtl() ? MFT_RIGHTORDER : 0u);
    ::InsertMenuItemW(menu, static_cast<UINT>(::GetMenuItemCount(menu)), TRUE, &mii);
}

}  // namespace

Choice Show(HWND owner, POINT pt, const Status& st, const durations::List& list, const until::Recent& recent,
            bool screenOff) {
    Choice choice;
    UniqueMenu menu(::CreatePopupMenu());
    if (!menu) return choice;
    const Mode mode = st.mode;
    WBuf<160> label;
    wchar_t text[64];
    MenuIcons icons(::GetDpiForWindow(owner));

    const bool active = mode == Mode::Active;
    AppendItem(menu.Get(), kCmdActive, i18n::Tr(S::MenuActive), active, true, icons.Get(kIconActive, active));

    // Scheduled > Follow weekly schedule / Edit schedule...
    HMENU sched = ::CreatePopupMenu();
    if (sched) {
        const bool scheduled = mode == Mode::Scheduled;
        AppendItem(sched, kCmdFollowSchedule, i18n::Tr(S::MenuFollowSchedule), scheduled, true,
                   icons.Get(kIconFollow, scheduled));
        AppendItem(sched, kCmdEditSchedule, i18n::Tr(S::MenuEditSchedule), false, false, icons.Get(kIconEdit));
        if (mode != Mode::Scheduled) {
            label.Assign(i18n::Tr(S::MenuScheduled));
        } else if (st.scheduleActive) {
            label.Assign(i18n::Tr(S::MenuScheduledActiveNow));
        } else if (!st.hasNextTransition) {
            label.Assign(i18n::Tr(S::MenuScheduledNever));
        } else {
            SYSTEMTIME now{};
            ::GetLocalTime(&now);
            status::FormatWhen(st.nextTransition, now, text, std::size(text));
            i18n::FmtId(label, S::MenuScheduledInactiveUntil, text);
        }
        // The menu owns 'sched'.
        AppendItem(menu.Get(), 0, label.c_str(), scheduled, true, icons.Get(kIconScheduled, scheduled), sched);
    }

    // Active for / Inactive for, from the user's list of durations.
    auto addTimed = [&](int pass) {
        const Mode timed = pass == 0 ? Mode::ActiveFor : Mode::InactiveFor;
        const UINT first = pass == 0 ? kCmdActiveForFirst : kCmdInactiveForFirst;
        HMENU sub = ::CreatePopupMenu();
        if (!sub) return;
        for (size_t i = 0; i < list.count; ++i) {
            durations::MenuLabel(list.minutes[i], text, std::size(text));
            AppendItem(sub, first + static_cast<UINT>(i), text, mode == timed && st.timedMinutes == list.minutes[i],
                       true);
        }
        if (mode == timed) {
            status::FormatRemaining(st.remainingMs, text, std::size(text));
            i18n::FmtId(label, pass == 0 ? S::MenuActiveForLeft : S::MenuInactiveForLeft, text);
        } else {
            label.Assign(i18n::Tr(pass == 0 ? S::MenuActiveFor : S::MenuInactiveFor));
        }
        const HBITMAP timedIcon = icons.Get(pass == 0 ? kIconActiveFor : kIconInactiveFor, mode == timed);
        AppendItem(menu.Get(), 0, label.c_str(), mode == timed, true, timedIcon, sub);
    };

    // Active until > the running target (ticked: click to end it), recent times at their next occurrence, and
    // "Choose date and time...". The targets are worked out now, so the item clicked is the time that was shown.
    SYSTEMTIME now{};
    ::GetLocalTime(&now);
    uint64_t recentUtc[until::kMaxRecent]{};
    auto addUntil = [&]() {
        HMENU sub = ::CreatePopupMenu();
        if (!sub) return;
        const bool running = mode == Mode::ActiveUntil;
        SYSTEMTIME target{};
        if (running && until::UtcToLocal(st.untilUtc, target)) {
            status::FormatDeadline(target, now, text, std::size(text));
            AppendItem(sub, kCmdUntilCancel, text, true, true);
            AppendSeparator(sub);
        } else {
            target = now;
        }
        int shown = 0;
        for (int i = 0; i < recent.count; ++i) {
            const SYSTEMTIME at = until::NextOccurrence(now, recent.minutes[i]);
            uint64_t utc = 0;
            if (!until::LocalToUtc(at, utc) || (running && utc == st.untilUtc)) continue;
            recentUtc[i] = utc;
            wchar_t time[32];
            status::FormatTime(at, time, std::size(time));
            i18n::FmtId(label, at.wDay == now.wDay ? S::MenuUntilToday : S::MenuUntilTomorrow, time);
            AppendItem(sub, kCmdUntilRecentFirst + static_cast<UINT>(i), label.c_str(), false, true);
            ++shown;
        }
        if (shown) AppendSeparator(sub);
        AppendItem(sub, kCmdUntilChoose, i18n::Tr(S::MenuUntilChoose), false, false);
        if (running) {
            status::FormatDeadline(target, now, text, std::size(text));
            i18n::FmtId(label, S::MenuActiveUntilAt, text);
        } else {
            label.Assign(i18n::Tr(S::MenuActiveUntil));
        }
        AppendItem(menu.Get(), 0, label.c_str(), running, true, icons.Get(kIconActiveUntil, running), sub);
    };

    addTimed(0);
    addUntil();
    addTimed(1);

    AppendSeparator(menu.Get());
    if (screenOff)
        AppendItem(menu.Get(), kCmdScreenOff, i18n::Tr(S::MenuScreenOff), false, false, icons.Get(kIconScreenOff));
    AppendItem(menu.Get(), kCmdSettings, i18n::Tr(S::MenuSettings), false, false, icons.Get(kIconSettings));
    AppendItem(menu.Get(), kCmdAbout, i18n::Tr(S::MenuAbout), false, false, icons.Get(kIconAbout));
    AppendItem(menu.Get(), kCmdExit, i18n::Tr(S::MenuExit), false, false, icons.Get(kIconExit));

    theme::ApplyMenus();
    UINT flags = TPM_RETURNCMD | TPM_RIGHTBUTTON | TPM_NONOTIFY;
    flags |= ::GetSystemMetrics(SM_MENUDROPALIGNMENT) ? TPM_RIGHTALIGN : TPM_LEFTALIGN;
    if (i18n::IsRtl()) flags |= TPM_LAYOUTRTL;
    // The standard tray-menu fix: foreground first, WM_NULL afterwards, so the menu closes on outside clicks.
    ::SetForegroundWindow(owner);
    const UINT cmd = static_cast<UINT>(::TrackPopupMenuEx(menu.Get(), flags, pt.x, pt.y, owner, nullptr));
    ::PostMessageW(owner, WM_NULL, 0, 0);

    using K = Choice::Kind;
    if (cmd == kCmdActive) choice.kind = K::Active;
    else if (cmd == kCmdFollowSchedule) choice.kind = K::FollowSchedule;
    else if (cmd == kCmdEditSchedule) choice.kind = K::EditSchedule;
    else if (cmd == kCmdScreenOff) choice.kind = K::ScreenOff;
    else if (cmd == kCmdUntilCancel) choice.kind = K::UntilCancel;
    else if (cmd == kCmdUntilChoose) choice.kind = K::UntilChoose;
    else if (cmd >= kCmdUntilRecentFirst && cmd - kCmdUntilRecentFirst < recent.count &&
             cmd - kCmdUntilRecentFirst < until::kMaxRecent) {
        const int i = static_cast<int>(cmd - kCmdUntilRecentFirst);
        choice.kind = K::UntilRecent;
        choice.minutes = recent.minutes[i];
        choice.utc = recentUtc[i];
    } else if (cmd == kCmdSettings) choice.kind = K::Settings;
    else if (cmd == kCmdAbout) choice.kind = K::About;
    else if (cmd == kCmdExit) choice.kind = K::Exit;
    else if (const size_t i = cmd - kCmdActiveForFirst;
             cmd >= kCmdActiveForFirst && i < list.count && i < durations::kMaxCount) {
        choice.kind = K::ActiveFor;
        choice.minutes = list.minutes[i];
    } else if (const size_t j = cmd - kCmdInactiveForFirst;
               cmd >= kCmdInactiveForFirst && j < list.count && j < durations::kMaxCount) {
        choice.kind = K::InactiveFor;
        choice.minutes = list.minutes[j];
    }
    return choice;
}

}  // namespace traymenu
