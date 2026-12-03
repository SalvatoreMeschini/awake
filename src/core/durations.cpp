// Timer durations.
// (C) 2026 Salvatore Meschini. MIT License.
#include "core/durations.h"

#include "core/i18n.h"
#include "util/wstr.h"

namespace durations {

namespace {

struct Known {
    uint16_t minutes;
    S label;
};

// The default list. Each value has its own translation key, so every language can use its plural rules.
constexpr Known kDefaults[] = {
    {5, S::Dur5m},   {15, S::Dur15m}, {30, S::Dur30m}, {45, S::Dur45m},  {60, S::Dur1h},    {120, S::Dur2h},
    {240, S::Dur4h}, {360, S::Dur6h}, {480, S::Dur8h}, {720, S::Dur12h}, {1440, S::Dur24h},
};

}  // namespace

List Defaults() {
    List l;
    for (const Known& k : kDefaults) l.minutes[l.count++] = k.minutes;
    return l;
}

bool IsDefault(const List& list) { return list == Defaults(); }

void Normalize(List& list) {
    // Keep valid values only.
    const size_t total = list.count < kMaxCount ? list.count : kMaxCount;
    size_t n = 0;
    for (size_t i = 0; i < total; ++i)
        if (list.minutes[i] >= 1 && list.minutes[i] <= kMaxMinutes) list.minutes[n++] = list.minutes[i];
    // Insertion sort (at most 16 items).
    uint16_t* m = list.minutes.data();
    for (size_t i = 1; i < n; ++i) {
        const uint16_t v = m[i];
        size_t j = i;
        while (j > 0 && m[j - 1] > v) {
            m[j] = m[j - 1];
            --j;
        }
        m[j] = v;
    }
    // Remove duplicates.
    size_t u = 0;
    for (size_t i = 0; i < n; ++i)
        if (u == 0 || list.minutes[u - 1] != list.minutes[i]) list.minutes[u++] = list.minutes[i];
    for (size_t i = u; i < kMaxCount; ++i) list.minutes[i] = 0;
    list.count = u;
}

bool Append(List& list, uint32_t minutes) {
    if (list.count >= kMaxCount) return false;
    list.minutes[list.count++] = static_cast<uint16_t>(minutes > kMaxMinutes ? kMaxMinutes : minutes);
    return true;
}

void RemoveAt(List& list, size_t index) {
    if (index >= list.count) return;
    for (size_t i = index; i + 1 < list.count; ++i) list.minutes[i] = list.minutes[i + 1];
    list.minutes[--list.count] = 0;
}

uint32_t Suggest(const List& list) {
    static constexpr uint16_t kCandidates[] = {10, 20, 60, 90, 180, 300, 600, 900, 1080, 2880, 1, 2, 3};
    for (uint16_t c : kCandidates) {
        bool used = false;
        for (size_t i = 0; i < list.count; ++i) used = used || list.minutes[i] == c;
        if (!used) return c;
    }
    return 1;
}

bool Parse(std::wstring_view text, List& out) {
    List l;
    text = Trim(text);
    while (!text.empty()) {
        const size_t comma = text.find(L',');
        std::wstring_view item = Trim(text.substr(0, comma));
        text = comma == std::wstring_view::npos ? std::wstring_view{} : text.substr(comma + 1);
        const size_t colon = item.find(L':');
        if (colon == std::wstring_view::npos) continue;
        uint32_t h = 0, m = 0;
        std::wstring_view ms = item.substr(colon + 1);
        if (!ParseUInt(item.substr(0, colon), kMaxHours, h) || ms.size() != 2 || !ParseUInt(ms, 59, m)) continue;
        const uint32_t total = h * 60 + m;
        if (total == 0) continue;
        if (l.count < kMaxCount) l.minutes[l.count++] = static_cast<uint16_t>(total);
    }
    Normalize(l);
    if (l.count == 0) return false;
    out = l;
    return true;
}

void Format(const List& list, wchar_t* out, size_t cap) {
    WBuf<kMaxCount * 8 + 8> b;
    for (size_t i = 0; i < list.count; ++i) {
        if (i) b.Append(L',');
        b.AppendUInt(list.minutes[i] / 60u).Append(L':').AppendUInt(list.minutes[i] % 60u, 2);
    }
    CopyStr(out, cap, b.view());
}

void FormatShort(uint32_t minutes, wchar_t* out, size_t cap) {
    const uint32_t h = minutes / 60, m = minutes % 60;
    WBuf<64> b;
    if (h > 0) {
        b.AppendUInt(h).Append(L' ').Append(i18n::Tr(S::UnitHours));
        if (m > 0) b.Append(L' ');
    }
    if (m > 0 || h == 0) b.AppendUInt(m).Append(L' ').Append(i18n::Tr(S::UnitMinutes));
    CopyStr(out, cap, b.view());
}

void MenuLabel(uint32_t minutes, wchar_t* out, size_t cap) {
    for (const Known& k : kDefaults) {
        if (k.minutes == minutes) {
            CopyStr(out, cap, i18n::Tr(k.label));
            return;
        }
    }
    FormatShort(minutes, out, cap);
}

}  // namespace durations
