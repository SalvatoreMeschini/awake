// Human-readable status: the tray tooltip, remaining times and "until" times.
// (C) 2026 Salvatore Meschini. MIT License.
#pragma once

#include "util/win.h"
#include "core/mode.h"

#include <cstdint>

// A snapshot of what Awake is doing, taken by App::Evaluate.
struct Status {
    Mode mode = Mode::Active;
    Effective effective{};
    bool scheduleActive = false;     // the schedule marks the current half hour
    bool hasNextTransition = false;  // false when the schedule is all on or all off
    SYSTEMTIME nextTransition{};     // local time of the next schedule change
    uint64_t remainingMs = 0;        // timed modes
    uint32_t timedMinutes = 0;       // the running timed item
};

namespace status {

// "1 h 12 min", "25 min" (rounded up to the minute).
void FormatRemaining(uint64_t ms, wchar_t* out, size_t cap);
// "17:00" for today, otherwise "Mon 09:00" (day in the UI language, time in the user's 12/24-hour format).
void FormatWhen(const SYSTEMTIME& when, const SYSTEMTIME& now, wchar_t* out, size_t cap);
// The tray tooltip, e.g. "Awake: Active, 1 h 12 min left".
void Tooltip(const Status& s, wchar_t* out, size_t cap);

}  // namespace status
