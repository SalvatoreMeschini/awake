// The tray menu: rebuilt every time it opens, so it always matches the state, the language and the durations.
// (C) 2026 Salvatore Meschini. MIT License.
#pragma once

#include "app/status_text.h"
#include "core/durations.h"

namespace traymenu {

struct Choice {
    enum class Kind : uint8_t {
        None,
        Active,
        FollowSchedule,
        EditSchedule,
        ActiveFor,
        InactiveFor,
        ScreenOff,
        Settings,
        About,
        Exit
    };
    Kind kind = Kind::None;
    uint32_t minutes = 0;  // ActiveFor / InactiveFor
};

// Shows the menu at 'pt' (screen coordinates) and returns what the user picked. 'screenOff' adds "Turn off the screen
// now" (pointless while Awake simulates input: the next key it presses would turn the screen back on).
Choice Show(HWND owner, POINT pt, const Status& status, const durations::List& list, bool screenOff);

}  // namespace traymenu
