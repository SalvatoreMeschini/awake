// "Active until": the target date and time, typed times of day, recent targets and the settings file format.
// Pure logic plus the Windows time conversions (like core/schedule), unit-tested.
// (C) 2026 Salvatore Meschini. MIT License.
#pragma once

#include "util/win.h"

#include <cstdint>
#include <string_view>

namespace until {

// Times in UTC are FILETIME values (100 ns units since 1601) held in a uint64_t; 0 means "none".
constexpr uint64_t kTicksPerMinute = 600000000ull;
constexpr int kMinutesPerDay = 24 * 60;
constexpr int kDaysAhead = 28;    // the window offers today and the next four weeks
constexpr int kStepMinutes = 15;  // the arrow keys of the time field
constexpr int kMaxRecent = 3;     // recent target times in the tray menu

uint64_t NowUtc();
// Local wall-clock time to UTC and back, in the current time zone (with its daylight saving rules).
bool LocalToUtc(const SYSTEMTIME& local, uint64_t& utc);
bool UtcToLocal(uint64_t utc, SYSTEMTIME& local);

inline int MinuteOfDay(const SYSTEMTIME& st) { return st.wHour * 60 + st.wMinute; }
// The date of 'day' plus 'days' (calendar arithmetic), at 'minuteOfDay'. wDayOfWeek is filled in.
SYSTEMTIME DayAt(const SYSTEMTIME& day, int days, int minuteOfDay);
// Whole calendar days from the date of 'from' to the date of 'to' (negative when 'to' is earlier).
int DaysBetween(const SYSTEMTIME& from, const SYSTEMTIME& to);
// The next time the clock shows 'minuteOfDay': today if that minute is still ahead, otherwise tomorrow.
SYSTEMTIME NextOccurrence(const SYSTEMTIME& nowLocal, int minuteOfDay);

// The arrow keys of the time field: the next or previous multiple of kStepMinutes, kept within the day.
int StepUp(int minuteOfDay);
int StepDown(int minuteOfDay);

// Reads a time of day as people type it: "18:00", "18.00", "18h30", "1800", "18", "6:30 pm", "6 PM", "6.30p".
// 'am' and 'pm' are the locale's designators (either may be empty, and they may come first, as in Korean);
// "am"/"pm", "a.m."/"p.m." and "a"/"p" always work. Digits in other scripts (Arabic-Indic, Devanagari, ...) count.
bool ParseTimeOfDay(std::wstring_view text, std::wstring_view am, std::wstring_view pm, int& minuteOfDay);

// The settings file format: "2026-12-07T08:00Z" (UTC, to the minute).
void FormatUtc(uint64_t utc, wchar_t* out, size_t cap);
bool ParseUtc(std::wstring_view text, uint64_t& utc);

// Recent target times of day, most recent first. The tray menu offers each one at its next occurrence.
struct Recent {
    uint16_t minutes[kMaxRecent]{};
    uint8_t count = 0;
    bool operator==(const Recent&) const = default;
};
// Puts 'minuteOfDay' first, removing an earlier copy and keeping at most kMaxRecent.
void Remember(Recent& r, int minuteOfDay);
// "18:00,09:00" (24-hour, most recent first). Fails on anything malformed; an empty text is an empty list.
bool ParseRecent(std::wstring_view text, Recent& out);
void FormatRecent(const Recent& r, wchar_t* out, size_t cap);

}  // namespace until
