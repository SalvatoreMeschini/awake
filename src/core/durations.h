// The list of durations offered by the "Active for" and "Inactive for" menus. Pure logic, unit-tested.
// (C) 2026 Salvatore Meschini. MIT License.
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <string_view>

namespace durations {

constexpr size_t kMaxCount = 16;
constexpr uint32_t kMaxHours = 99;
constexpr uint32_t kMaxMinutes = kMaxHours * 60 + 59;  // 99 h 59 min

// Durations in minutes. Normalised lists are sorted ascending, without duplicates, each in [1, kMaxMinutes].
struct List {
    std::array<uint16_t, kMaxCount> minutes{};
    size_t count = 0;

    bool operator==(const List& o) const {
        if (count != o.count) return false;
        for (size_t i = 0; i < count; ++i)
            if (minutes[i] != o.minutes[i]) return false;
        return true;
    }
};

// 5, 15, 30 and 45 minutes; 1, 2, 4, 6, 8, 12 and 24 hours.
List Defaults();
bool IsDefault(const List& list);

// Drops out-of-range values, sorts and removes duplicates.
void Normalize(List& list);

// Appends a value (not normalised). Returns false when the list is full.
bool Append(List& list, uint32_t minutes);
// Removes the item at 'index'.
void RemoveAt(List& list, size_t index);
// A sensible value for a new item: the first of 10 min, 20 min, 1 h, ... that is not in the list yet.
uint32_t Suggest(const List& list);

// Parses "0:05,1:30,24:00" (hours:minutes, minutes 00-59). Invalid items are skipped; the result is normalised.
// Returns false (and leaves 'out' alone) when nothing valid is left.
bool Parse(std::wstring_view text, List& out);
// The inverse of Parse.
void Format(const List& list, wchar_t* out, size_t cap);

// "1 h 30 min", "45 min", "2 h" with the translated unit abbreviations.
void FormatShort(uint32_t minutes, wchar_t* out, size_t cap);
// The menu label: the translated wording for the default values ("1 hour", "15 minutes"), otherwise FormatShort.
void MenuLabel(uint32_t minutes, wchar_t* out, size_t cap);

}  // namespace durations
