// The tray menu: rebuilt every time it opens, so it always matches the state, the language and the durations.
// (C) 2026 Salvatore Meschini. MIT License.
#pragma once

#include "app/status_text.h"
#include "core/durations.h"
#include "core/until.h"

namespace traymenu {

struct Choice {
    enum class Kind : uint8_t {
        None,
        Active,
        FollowSchedule,
        EditSchedule,
        ActiveFor,
        InactiveFor,
        UntilRecent,  // a recent time: start Active until 'utc'
        UntilCancel,  // the running Active until (ticked): end it
        UntilChoose,  // open the Active until window
        ScreenOff,
        Settings,
        About,
        Exit
    };
    Kind kind = Kind::None;
    uint32_t minutes = 0;  // ActiveFor / InactiveFor; UntilRecent: the time of day, in minutes
    uint64_t utc = 0;      // UntilRecent: the target (UTC FILETIME)
};

// Shows the menu at 'pt' (screen coordinates) and returns what the user picked. 'screenOff' adds "Turn off the screen
// now" (pointless while Awake simulates input: the next key it presses would turn the screen back on).
// 'recent' holds the recent Active until times of day.
Choice Show(HWND owner, POINT pt, const Status& status, const durations::List& list, const until::Recent& recent,
            bool screenOff);

}  // namespace traymenu
