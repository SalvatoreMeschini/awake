// Weekly schedule: 7 days x 48 half-hour slots, stored as bitmasks. Pure logic, unit-tested.
// (C) 2026 Salvatore Meschini. MIT License.
#pragma once

#include "util/win.h"
#include <array>
#include <cstdint>
#include <string_view>

namespace schedule {

constexpr int kDays = 7;
constexpr int kSlots = 48;  // 30-minute slots per day
constexpr uint64_t kAllSlots = (uint64_t{1} << kSlots) - 1;

// Index 0 is Monday, 6 is Sunday. Bits 0..47 are used; bit n covers [n*30 min, (n+1)*30 min).
struct WeekMask {
    std::array<uint64_t, kDays> days{};
    bool operator==(const WeekMask&) const = default;
};

// Working days: bit d is set when Monday-based day d is a working day.
using DayMask = uint8_t;
constexpr DayMask kMondayToFriday = 0x1F;
constexpr DayMask kEveryDay = 0x7F;

WeekMask DefaultWeek(DayMask workDays = kMondayToFriday);  // 09:00-17:00 on each working day (also the preset)
WeekMask AllWeek();

// Working days for an ISO 3166 region code ("SA", "IL", ...), from the CLDR weekend data. Regions with a
// Saturday-Sunday weekend, unknown regions and an empty code get Monday-Friday.
DayMask RegionWorkDays(std::wstring_view region);
// Working days for the user's Windows region (Country or region, else the regional format).
DayMask UserWorkDays();
// "Sun,Mon,Tue,Wed,Thu" (any order, any case). Fails on an empty list or an unknown name.
bool ParseWorkDays(std::wstring_view text, DayMask& out);
void FormatWorkDays(DayMask days, wchar_t* out, size_t cap);  // Monday first: "Mon,Tue,Wed,Thu,Sun"
// A short label for the working days in week order, starting at 'firstDay' (0 = Monday): consecutive days become
// a range ("Sun–Thu", including runs across the end of the week), and separate runs are joined with ", ".
// 'names' holds the seven day names, Monday first.
void FormatDayRange(DayMask days, int firstDay, const wchar_t* const* names, wchar_t* out, size_t cap);

// Parses "09:00-17:00,13:00-17:30" (empty = no slots). Times must be on 30-minute boundaries; 24:00 is a valid end.
bool ParseDay(std::wstring_view text, uint64_t& mask);
// Formats a day as comma-separated ranges ("" when empty). 'cap' should be at least 24*12 characters.
void FormatDay(uint64_t mask, wchar_t* out, size_t cap);

// SYSTEMTIME.wDayOfWeek is 0 = Sunday; this returns 0 = Monday.
inline int MondayIndex(const SYSTEMTIME& st) { return (st.wDayOfWeek + 6) % 7; }
inline int SlotOf(const SYSTEMTIME& st) { return st.wHour * 2 + (st.wMinute >= 30 ? 1 : 0); }

bool IsSlotActive(const WeekMask& w, int day, int slot);
void SetSlot(WeekMask& w, int day, int slot, bool on);
bool IsActiveAt(const WeekMask& w, const SYSTEMTIME& local);
int ActiveSlotCount(const WeekMask& w);
bool IsEmpty(const WeekMask& w);
bool IsFull(const WeekMask& w);

// Finds the next local time at which the active state changes, starting from 'local'.
// Returns false when the state never changes (all on or all off).
bool NextTransition(const WeekMask& w, const SYSTEMTIME& local, SYSTEMTIME& transitionLocal);

// Adds minutes to a SYSTEMTIME using plain calendar arithmetic (no time-zone rules).
SYSTEMTIME AddMinutes(const SYSTEMTIME& st, int64_t minutes);

// Milliseconds from 'nowUtc' until local wall-clock time 'targetLocal', honouring DST.
// 'tz' selects the time zone; nullptr means the current system time zone.
int64_t MsUntilLocal(const FILETIME& nowUtc, const SYSTEMTIME& targetLocal, const TIME_ZONE_INFORMATION* tz);

}  // namespace schedule
