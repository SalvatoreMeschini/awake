// Weekly schedule logic.
// (C) 2026 Salvatore Meschini. MIT License.
#include "core/schedule.h"

#include "util/wstr.h"

namespace schedule {

namespace {

constexpr int kWeekSlots = kDays * kSlots;

uint64_t RangeMask(int from, int to) {  // slots [from, to)
    if (to <= from) return 0;
    uint64_t hi = (to >= 64) ? ~uint64_t{0} : ((uint64_t{1} << to) - 1);
    uint64_t lo = (uint64_t{1} << from) - 1;
    return (hi & ~lo) & kAllSlots;
}

// Parses "HH:MM" into a slot boundary (0..48). Minutes must be 00 or 30.
bool ParseBoundary(std::wstring_view s, int& boundary) {
    s = Trim(s);
    size_t colon = s.find(L':');
    if (colon == std::wstring_view::npos) return false;
    uint32_t h = 0, m = 0;
    if (!ParseUInt(s.substr(0, colon), 24, h)) return false;
    std::wstring_view ms = s.substr(colon + 1);
    if (ms.size() != 2 || !ParseUInt(ms, 59, m)) return false;
    if (m != 0 && m != 30) return false;
    if (h == 24 && m != 0) return false;
    boundary = static_cast<int>(h * 2 + m / 30);
    return true;
}

void AppendBoundary(WBuf<400>& b, int boundary) {
    b.AppendUInt(static_cast<uint64_t>(boundary / 2), 2);
    b.Append(L':');
    b.Append((boundary % 2 != 0) ? L"30" : L"00");
}

}  // namespace

WeekMask DefaultWeek(DayMask workDays) {
    WeekMask w;
    for (int d = 0; d < kDays; ++d)
        if (workDays & (1u << d)) w.days[static_cast<size_t>(d)] = RangeMask(18, 34);  // 09:00-17:00
    return w;
}

DayMask RegionWorkDays(std::wstring_view region) {
    // CLDR 49 weekData, plus Bangladesh (Friday-Saturday weekend, not listed in CLDR). India and Uganda have a
    // Sunday-only weekend in CLDR, but office work there is mostly Monday-Friday, so they keep the default.
    constexpr DayMask kSundayToThursday = 0x4F;     // weekend Friday-Saturday
    constexpr DayMask kSaturdayToThursday = 0x6F;   // weekend Friday
    constexpr DayMask kSaturdayToWednesday = 0x67;  // weekend Thursday-Friday
    struct Entry {
        const wchar_t* codes;
        DayMask days;
    };
    static constexpr Entry kTable[] = {
        {L"BD BH DZ EG IL IQ JO KW LY OM QA SA SD SY YE", kSundayToThursday},
        {L"IR", kSaturdayToThursday},
        {L"AF", kSaturdayToWednesday},
    };
    region = Trim(region);
    if (region.size() != 2) return kMondayToFriday;
    for (const Entry& e : kTable) {
        for (std::wstring_view codes = e.codes; codes.size() >= 2;) {
            if (EqualsI(codes.substr(0, 2), region)) return e.days;
            codes = codes.substr(codes.size() > 2 ? 3 : 2);
        }
    }
    return kMondayToFriday;
}

DayMask UserWorkDays() {
    // The "Country or region" setting says where the user is; the regional format is only a fallback (people
    // often keep an English format abroad).
    wchar_t region[16] = L"";
    const GEOID geo = ::GetUserGeoID(GEOCLASS_NATION);
    if (geo == GEOID_NOT_AVAILABLE || ::GetGeoInfoW(geo, GEO_ISO2, region, 16, 0) == 0) region[0] = 0;
    if (std::wstring_view(region).size() != 2 &&
        ::GetLocaleInfoEx(LOCALE_NAME_USER_DEFAULT, LOCALE_SISO3166CTRYNAME, region, 16) == 0)
        return kMondayToFriday;
    return RegionWorkDays(region);
}

namespace {
constexpr const wchar_t* kDayKeys[kDays] = {L"Mon", L"Tue", L"Wed", L"Thu", L"Fri", L"Sat", L"Sun"};
}

bool ParseWorkDays(std::wstring_view text, DayMask& out) {
    DayMask days = 0;
    text = Trim(text);
    if (text.empty()) return false;
    while (true) {
        const size_t comma = text.find(L',');
        const std::wstring_view part = Trim(text.substr(0, comma));
        int d = 0;
        while (d < kDays && !EqualsI(part, kDayKeys[d])) ++d;
        if (d == kDays) return false;
        days = static_cast<DayMask>(days | (1u << d));
        if (comma == std::wstring_view::npos) break;
        text = text.substr(comma + 1);
    }
    out = days;
    return true;
}

void FormatWorkDays(DayMask days, wchar_t* out, size_t cap) {
    WBuf<40> b;
    for (int d = 0; d < kDays; ++d) {
        if (!(days & (1u << d))) continue;
        if (!b.empty()) b.Append(L',');
        b.Append(kDayKeys[d]);
    }
    CopyStr(out, cap, b.view());
}

void FormatDayRange(DayMask days, int firstDay, const wchar_t* const* names, wchar_t* out, size_t cap) {
    WBuf<512> b;
    days = static_cast<DayMask>(days & kEveryDay);
    firstDay = ((firstDay % kDays) + kDays) % kDays;
    auto has = [&](int d) { return (days >> (((d % kDays) + kDays) % kDays)) & 1u; };
    // Days in week order from the first day of the week. A single run of days that wraps around the end of the
    // week (Saturday to Wednesday in a Monday-first week) starts where the run starts instead.
    int start = firstDay;
    int runs = 0, runStart = 0;
    for (int d = 0; d < kDays; ++d) {
        if (has(d) && !has(d - 1)) {
            ++runs;
            runStart = d;
        }
    }
    if (runs == 1) start = runStart;
    for (int i = 0; i < kDays;) {
        const int d = (start + i) % kDays;
        if (!has(d)) {
            ++i;
            continue;
        }
        int len = 1;
        while (i + len < kDays && has(start + i + len)) ++len;
        if (!b.empty()) b.Append(L", ");
        b.Append(names[d]);
        if (len > 1) b.Append(L'–').Append(names[(d + len - 1) % kDays]);
        i += len;
    }
    CopyStr(out, cap, b.view());
}

WeekMask AllWeek() {
    WeekMask w;
    for (auto& d : w.days) d = kAllSlots;
    return w;
}

bool ParseDay(std::wstring_view text, uint64_t& mask) {
    uint64_t result = 0;
    text = Trim(text);
    while (!text.empty()) {
        size_t comma = text.find(L',');
        std::wstring_view part = Trim(text.substr(0, comma));
        text = comma == std::wstring_view::npos ? std::wstring_view{} : text.substr(comma + 1);
        if (part.empty()) {
            if (comma == std::wstring_view::npos) break;
            return false;  // ",," or trailing comma
        }
        size_t dash = part.find(L'-');
        if (dash == std::wstring_view::npos) return false;
        int from = 0, to = 0;
        if (!ParseBoundary(part.substr(0, dash), from) || !ParseBoundary(part.substr(dash + 1), to)) return false;
        if (from >= kSlots || to <= from) return false;
        result |= RangeMask(from, to);
    }
    mask = result;
    return true;
}

void FormatDay(uint64_t mask, wchar_t* out, size_t cap) {
    WBuf<400> b;
    mask &= kAllSlots;
    int s = 0;
    while (s < kSlots) {
        if (!(mask & (uint64_t{1} << s))) {
            ++s;
            continue;
        }
        int e = s;
        while (e < kSlots && (mask & (uint64_t{1} << e))) ++e;
        if (!b.empty()) b.Append(L',');
        AppendBoundary(b, s);
        b.Append(L'-');
        AppendBoundary(b, e);
        s = e;
    }
    CopyStr(out, cap, b.view());
}

bool IsSlotActive(const WeekMask& w, int day, int slot) {
    if (day < 0 || day >= kDays || slot < 0 || slot >= kSlots) return false;
    return (w.days[static_cast<size_t>(day)] >> slot) & 1u;
}

void SetSlot(WeekMask& w, int day, int slot, bool on) {
    if (day < 0 || day >= kDays || slot < 0 || slot >= kSlots) return;
    uint64_t bit = uint64_t{1} << slot;
    auto& d = w.days[static_cast<size_t>(day)];
    d = on ? (d | bit) : (d & ~bit);
}

bool IsActiveAt(const WeekMask& w, const SYSTEMTIME& local) {
    return IsSlotActive(w, MondayIndex(local), SlotOf(local));
}

int ActiveSlotCount(const WeekMask& w) {
    int n = 0;
    for (uint64_t d : w.days) {
        d &= kAllSlots;
        while (d) {
            d &= d - 1;
            ++n;
        }
    }
    return n;
}

bool IsEmpty(const WeekMask& w) { return ActiveSlotCount(w) == 0; }
bool IsFull(const WeekMask& w) { return ActiveSlotCount(w) == kWeekSlots; }

SYSTEMTIME AddMinutes(const SYSTEMTIME& st, int64_t minutes) {
    FILETIME ft{};
    SYSTEMTIME base = st;
    base.wSecond = 0;
    base.wMilliseconds = 0;
    if (!::SystemTimeToFileTime(&base, &ft)) return st;
    ULARGE_INTEGER u;
    u.LowPart = ft.dwLowDateTime;
    u.HighPart = ft.dwHighDateTime;
    u.QuadPart = static_cast<ULONGLONG>(static_cast<LONGLONG>(u.QuadPart) + minutes * 60LL * 10000000LL);
    ft.dwLowDateTime = u.LowPart;
    ft.dwHighDateTime = u.HighPart;
    SYSTEMTIME out{};
    if (!::FileTimeToSystemTime(&ft, &out)) return st;
    return out;
}

bool NextTransition(const WeekMask& w, const SYSTEMTIME& local, SYSTEMTIME& transitionLocal) {
    const int start = MondayIndex(local) * kSlots + SlotOf(local);
    const bool cur = IsSlotActive(w, start / kSlots, start % kSlots);
    for (int k = 1; k <= kWeekSlots; ++k) {
        int s = (start + k) % kWeekSlots;
        if (IsSlotActive(w, s / kSlots, s % kSlots) != cur) {
            const int minuteInSlot = (local.wHour * 60 + local.wMinute) % 30;
            transitionLocal = AddMinutes(local, static_cast<int64_t>(k) * 30 - minuteInSlot);
            return true;
        }
    }
    return false;
}

int64_t MsUntilLocal(const FILETIME& nowUtc, const SYSTEMTIME& targetLocal, const TIME_ZONE_INFORMATION* tz) {
    SYSTEMTIME targetUtc{};
    if (!::TzSpecificLocalTimeToSystemTime(tz, &targetLocal, &targetUtc)) return -1;
    FILETIME ft{};
    if (!::SystemTimeToFileTime(&targetUtc, &ft)) return -1;
    ULARGE_INTEGER a, b;
    a.LowPart = ft.dwLowDateTime;
    a.HighPart = ft.dwHighDateTime;
    b.LowPart = nowUtc.dwLowDateTime;
    b.HighPart = nowUtc.dwHighDateTime;
    return (static_cast<int64_t>(a.QuadPart) - static_cast<int64_t>(b.QuadPart)) / 10000;
}

}  // namespace schedule
