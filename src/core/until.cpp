// "Active until" helpers.
// (C) 2026 Salvatore Meschini. MIT License.
#include "core/until.h"

#include "core/schedule.h"
#include "util/wstr.h"

namespace until {

namespace {

constexpr uint64_t kTicksPerDay = kTicksPerMinute * kMinutesPerDay;

uint64_t ToU64(const FILETIME& ft) { return (uint64_t{ft.dwHighDateTime} << 32) | ft.dwLowDateTime; }
FILETIME ToFileTime(uint64_t v) { return {static_cast<DWORD>(v), static_cast<DWORD>(v >> 32)}; }

// Midnight of the date in 'st', as a FILETIME count with no time zone (for calendar arithmetic).
bool DateTicks(const SYSTEMTIME& st, uint64_t& out) {
    SYSTEMTIME d{};
    d.wYear = st.wYear;
    d.wMonth = st.wMonth;
    d.wDay = st.wDay;
    FILETIME ft{};
    if (!::SystemTimeToFileTime(&d, &ft)) return false;
    out = ToU64(ft);
    return true;
}

// The ASCII value of a decimal digit in any of the common scripts, or -1.
int DigitValue(wchar_t c) {
    static constexpr wchar_t kZeros[] = {L'0',   0x0660, 0x06F0, 0x07C0, 0x0966, 0x09E6, 0x0A66, 0x0AE6, 0x0B66,
                                         0x0BE6, 0x0C66, 0x0CE6, 0x0D66, 0x0E50, 0x0ED0, 0x0F20, 0x1040, 0xFF10};
    for (wchar_t z : kZeros)
        if (c >= z && c <= z + 9) return c - z;
    return -1;
}

bool IsLetter(wchar_t c) { return ::IsCharAlphaW(c) != FALSE; }

// Lowercase copy (designators and the text are compared case-insensitively).
void Lower(std::wstring_view in, WBuf<64>& out) {
    out.Assign(in);
    if (!out.empty()) ::CharLowerBuffW(out.data(), static_cast<DWORD>(out.size()));
}

// Removes 'designator' from the end or (for the locale's own designators) the start of 'text'.
bool StripDesignator(std::wstring_view& text, std::wstring_view designator, bool allowPrefix) {
    if (designator.empty() || text.size() <= designator.size()) return false;
    if (text.substr(text.size() - designator.size()) == designator) {
        text = Trim(text.substr(0, text.size() - designator.size()));
        return true;
    }
    if (allowPrefix && text.substr(0, designator.size()) == designator) {
        text = Trim(text.substr(designator.size()));
        return true;
    }
    return false;
}

bool ParseHhMm(std::wstring_view s, int& minuteOfDay) {
    s = Trim(s);
    const size_t colon = s.find(L':');
    if (colon == std::wstring_view::npos || colon == 0 || colon > 2 || s.size() != colon + 3) return false;
    int h = 0, m = 0;
    for (size_t i = 0; i < s.size(); ++i) {
        if (i == colon) continue;
        if (s[i] < L'0' || s[i] > L'9') return false;
        (i < colon ? h : m) = (i < colon ? h : m) * 10 + (s[i] - L'0');
    }
    if (h > 23 || m > 59) return false;
    minuteOfDay = h * 60 + m;
    return true;
}

}  // namespace

uint64_t NowUtc() {
    FILETIME ft{};
    ::GetSystemTimeAsFileTime(&ft);
    return ToU64(ft);
}

bool LocalToUtc(const SYSTEMTIME& local, uint64_t& utc) {
    SYSTEMTIME l = local, u{};
    l.wSecond = 0;
    l.wMilliseconds = 0;
    FILETIME ft{};
    if (!::TzSpecificLocalTimeToSystemTime(nullptr, &l, &u) || !::SystemTimeToFileTime(&u, &ft)) return false;
    utc = ToU64(ft);
    return utc != 0;
}

bool UtcToLocal(uint64_t utc, SYSTEMTIME& local) {
    const FILETIME ft = ToFileTime(utc);
    SYSTEMTIME u{};
    return ::FileTimeToSystemTime(&ft, &u) && ::SystemTimeToTzSpecificLocalTime(nullptr, &u, &local);
}

SYSTEMTIME DayAt(const SYSTEMTIME& day, int days, int minuteOfDay) {
    SYSTEMTIME base{};
    base.wYear = day.wYear;
    base.wMonth = day.wMonth;
    base.wDay = day.wDay;
    return schedule::AddMinutes(base, int64_t{days} * kMinutesPerDay + minuteOfDay);
}

int DaysBetween(const SYSTEMTIME& from, const SYSTEMTIME& to) {
    uint64_t a = 0, b = 0;
    if (!DateTicks(from, a) || !DateTicks(to, b)) return 0;
    return static_cast<int>((static_cast<int64_t>(b) - static_cast<int64_t>(a)) / static_cast<int64_t>(kTicksPerDay));
}

SYSTEMTIME NextOccurrence(const SYSTEMTIME& nowLocal, int minuteOfDay) {
    return DayAt(nowLocal, minuteOfDay > MinuteOfDay(nowLocal) ? 0 : 1, minuteOfDay);
}

int StepUp(int minuteOfDay) {
    const int next = (minuteOfDay / kStepMinutes + 1) * kStepMinutes;
    return next < kMinutesPerDay ? next : minuteOfDay;
}

int StepDown(int minuteOfDay) {
    const int prev =
        (minuteOfDay % kStepMinutes != 0) ? (minuteOfDay / kStepMinutes) * kStepMinutes : minuteOfDay - kStepMinutes;
    return prev >= 0 ? prev : minuteOfDay;
}

bool ParseTimeOfDay(std::wstring_view text, std::wstring_view am, std::wstring_view pm, int& minuteOfDay) {
    WBuf<64> lower, lowerAm, lowerPm;
    if (Trim(text).size() >= lower.capacity()) return false;
    Lower(Trim(text), lower);
    Lower(Trim(am), lowerAm);
    Lower(Trim(pm), lowerPm);
    std::wstring_view t = lower.view();

    // The designator, if any: the locale's own first (they may also come first, as in Korean), then English.
    int half = -1;  // -1: 24-hour, 0: am, 1: pm
    if (StripDesignator(t, lowerPm.view(), true)) half = 1;
    else if (StripDesignator(t, lowerAm.view(), true)) half = 0;
    else {
        struct English {
            const wchar_t* text;
            int half;
        };
        for (const English& e : {English{L"p.m.", 1}, English{L"a.m.", 0}, English{L"pm", 1}, English{L"am", 0},
                                 English{L"p", 1}, English{L"a", 0}}) {
            if (StripDesignator(t, e.text, false)) {
                half = e.half;
                break;
            }
        }
    }

    // One or two runs of digits; anything between them that isn't a letter (or is the "h" of "18h30") separates.
    int runs[2] = {0, 0}, runLen[2] = {0, 0};
    int run = -1;
    bool inRun = false;
    for (wchar_t c : t) {
        const int d = DigitValue(c);
        if (d >= 0) {
            if (!inRun) {
                if (++run > 1) return false;
                inRun = true;
            }
            if (++runLen[run] > 4) return false;
            runs[run] = runs[run] * 10 + d;
            continue;
        }
        inRun = false;
        if (IsLetter(c) && c != L'h') return false;
    }
    int h = 0, m = 0;
    if (run == 0) {
        if (runLen[0] <= 2) h = runs[0];
        else {
            h = runs[0] / 100;
            m = runs[0] % 100;
        }
    } else if (run == 1) {
        if (runLen[0] > 2 || runLen[1] != 2) return false;
        h = runs[0];
        m = runs[1];
    } else {
        return false;
    }
    if (m > 59) return false;
    if (half >= 0) {
        if (h < 1 || h > 12) return false;
        h = h % 12 + (half == 1 ? 12 : 0);
    } else if (h > 23) {
        return false;
    }
    minuteOfDay = h * 60 + m;
    return true;
}

void FormatUtc(uint64_t utc, wchar_t* out, size_t cap) {
    WBuf<32> b;
    const FILETIME ft = ToFileTime(utc);
    SYSTEMTIME st{};
    if (utc && ::FileTimeToSystemTime(&ft, &st)) {
        b.AppendUInt(st.wYear, 4).Append(L'-').AppendUInt(st.wMonth, 2).Append(L'-').AppendUInt(st.wDay, 2);
        b.Append(L'T').AppendUInt(st.wHour, 2).Append(L':').AppendUInt(st.wMinute, 2).Append(L'Z');
    }
    CopyStr(out, cap, b.view());
}

bool ParseUtc(std::wstring_view text, uint64_t& utc) {
    const std::wstring_view t = Trim(text);
    // "2026-12-07T08:00Z"
    if (t.size() != 17 || t[4] != L'-' || t[7] != L'-' || (t[10] != L'T' && t[10] != L't') || t[13] != L':' ||
        (t[16] != L'Z' && t[16] != L'z'))
        return false;
    auto num = [&t](size_t pos, size_t len, int& out) {
        out = 0;
        for (size_t i = pos; i < pos + len; ++i) {
            if (t[i] < L'0' || t[i] > L'9') return false;
            out = out * 10 + (t[i] - L'0');
        }
        return true;
    };
    int y = 0, mo = 0, d = 0, h = 0, mi = 0;
    if (!num(0, 4, y) || !num(5, 2, mo) || !num(8, 2, d) || !num(11, 2, h) || !num(14, 2, mi)) return false;
    if (h > 23 || mi > 59) return false;
    SYSTEMTIME st{};
    st.wYear = static_cast<WORD>(y);
    st.wMonth = static_cast<WORD>(mo);
    st.wDay = static_cast<WORD>(d);
    st.wHour = static_cast<WORD>(h);
    st.wMinute = static_cast<WORD>(mi);
    FILETIME ft{};
    if (!::SystemTimeToFileTime(&st, &ft)) return false;  // also rejects 2026-02-30
    utc = ToU64(ft);
    return utc != 0;
}

void Remember(Recent& r, int minuteOfDay) {
    if (minuteOfDay < 0 || minuteOfDay >= kMinutesPerDay) return;
    const auto m = static_cast<uint16_t>(minuteOfDay);
    int keep = 0;
    uint16_t rest[kMaxRecent]{};
    for (int i = 0; i < r.count; ++i)
        if (r.minutes[i] != m && keep < kMaxRecent - 1) rest[keep++] = r.minutes[i];
    r.minutes[0] = m;
    for (int i = 0; i < keep; ++i) r.minutes[i + 1] = rest[i];
    for (int i = keep + 1; i < kMaxRecent; ++i) r.minutes[i] = 0;
    r.count = static_cast<uint8_t>(keep + 1);
}

bool ParseRecent(std::wstring_view text, Recent& out) {
    Recent r;
    std::wstring_view s = Trim(text);
    // Reads in file order, then fills the list from the oldest so the first entry stays the most recent.
    int found[kMaxRecent]{};
    int n = 0;
    while (!s.empty()) {
        const size_t comma = s.find(L',');
        int m = 0;
        if (!ParseHhMm(s.substr(0, comma), m)) return false;
        bool seen = false;
        for (int i = 0; i < n; ++i) seen = seen || found[i] == m;
        if (!seen && n < kMaxRecent) found[n++] = m;
        if (comma == std::wstring_view::npos) break;
        s = s.substr(comma + 1);
    }
    for (int i = n - 1; i >= 0; --i) Remember(r, found[i]);
    out = r;
    return true;
}

void FormatRecent(const Recent& r, wchar_t* out, size_t cap) {
    WBuf<64> b;
    for (int i = 0; i < r.count; ++i) {
        if (i) b.Append(L',');
        b.AppendUInt(r.minutes[i] / 60, 2).Append(L':').AppendUInt(r.minutes[i] % 60, 2);
    }
    CopyStr(out, cap, b.view());
}

}  // namespace until
