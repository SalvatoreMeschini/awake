// Status text.
// (C) 2026 Salvatore Meschini. MIT License.
#include "app/status_text.h"

#include "core/durations.h"
#include "core/i18n.h"
#include "core/until.h"
#include "util/wstr.h"

namespace status {

void FormatRemaining(uint64_t ms, wchar_t* out, size_t cap) {
    uint64_t minutes = (ms + 59999) / 60000;
    if (minutes == 0) minutes = 1;
    if (minutes > 0xFFFFFFFFu) minutes = 0xFFFFFFFFu;
    durations::FormatShort(static_cast<uint32_t>(minutes), out, cap);
}

namespace {

// GetDateFormatEx in the UI language, falling back to the user's locale (a language Windows doesn't know).
bool DatePart(const SYSTEMTIME& when, DWORD flags, const wchar_t* format, wchar_t* out, int cap) {
    if (::GetDateFormatEx(i18n::Current().locale, flags, &when, format, out, cap, nullptr)) return true;
    if (::GetDateFormatEx(LOCALE_NAME_USER_DEFAULT, flags, &when, format, out, cap, nullptr)) return true;
    out[0] = 0;
    return false;
}

// "4 December" or "December 4", as the language writes a day of the month (the locale's month/day pattern;
// DATE_MONTHDAY is refused as an invalid flag); the short date if that isn't available.
void MonthDay(const SYSTEMTIME& when, wchar_t* out, int cap) {
    const wchar_t* const locales[] = {i18n::Current().locale, LOCALE_NAME_USER_DEFAULT};
    for (const wchar_t* locale : locales) {
        wchar_t picture[32];
        if (::GetLocaleInfoEx(locale, LOCALE_SMONTHDAY, picture, 32) &&
            ::GetDateFormatEx(locale, 0, &when, picture, out, cap, nullptr))
            return;
    }
    DatePart(when, DATE_SHORTDATE, nullptr, out, cap);
}

}  // namespace

void FormatTime(const SYSTEMTIME& when, wchar_t* out, size_t cap) {
    if (cap == 0) return;
    if (!::GetTimeFormatEx(LOCALE_NAME_USER_DEFAULT, TIME_NOSECONDS, &when, nullptr, out, static_cast<int>(cap)))
        out[0] = 0;
}

void FormatDeadline(const SYSTEMTIME& when, const SYSTEMTIME& now, wchar_t* out, size_t cap) {
    const int days = until::DaysBetween(now, when);
    if (days >= 0 && days < 7) {
        FormatWhen(when, now, out, cap);
        return;
    }
    wchar_t date[64], time[32];
    MonthDay(when, date, 64);
    FormatTime(when, time, 32);
    WBuf<128> b;
    b.Append(date);
    if (!b.empty()) b.Append(L' ');
    b.Append(time);
    CopyStr(out, cap, b.view());
}

void FormatLongDay(const SYSTEMTIME& day, wchar_t* out, size_t cap) {
    wchar_t name[32], date[64];
    DatePart(day, 0, L"dddd", name, 32);
    MonthDay(day, date, 64);
    WBuf<128> b;
    b.Append(name);
    if (!b.empty() && date[0]) b.Append(L' ');
    b.Append(date);
    CopyStr(out, cap, b.view());
}

void FormatWhen(const SYSTEMTIME& when, const SYSTEMTIME& now, wchar_t* out, size_t cap) {
    WBuf<64> b;
    if (when.wYear != now.wYear || when.wMonth != now.wMonth || when.wDay != now.wDay) {
        wchar_t day[32];
        if (!::GetDateFormatEx(i18n::Current().locale, 0, &when, L"ddd", day, 32, nullptr) &&
            !::GetDateFormatEx(LOCALE_NAME_USER_DEFAULT, 0, &when, L"ddd", day, 32, nullptr))
            day[0] = 0;
        b.Append(day);
        if (!b.empty()) b.Append(L' ');
    }
    wchar_t time[32];
    if (::GetTimeFormatEx(LOCALE_NAME_USER_DEFAULT, TIME_NOSECONDS, &when, nullptr, time, 32)) b.Append(time);
    CopyStr(out, cap, b.view());
}

void Tooltip(const Status& s, wchar_t* out, size_t cap) {
    WBuf<256> b;
    wchar_t arg[64];
    if (s.effective.pause == PauseReason::Locked) {
        b.Assign(i18n::Tr(S::TipPausedLocked));
    } else if (s.effective.pause == PauseReason::Battery) {
        b.Assign(i18n::Tr(S::TipPausedBattery));
    } else {
        switch (s.mode) {
        case Mode::Off: b.Assign(i18n::Tr(S::TipOff)); break;
        case Mode::Active: b.Assign(i18n::Tr(S::TipActive)); break;
        case Mode::ActiveFor:
        case Mode::InactiveFor:
            FormatRemaining(s.remainingMs, arg, std::size(arg));
            i18n::FmtId(b, s.mode == Mode::ActiveFor ? S::TipActiveLeft : S::TipInactiveLeft, arg);
            break;
        case Mode::ActiveUntil: {
            SYSTEMTIME now{}, when{};
            ::GetLocalTime(&now);
            if (!until::UtcToLocal(s.untilUtc, when)) when = now;
            FormatDeadline(when, now, arg, std::size(arg));
            wchar_t left[64];
            FormatRemaining(s.remainingMs, left, std::size(left));
            i18n::FmtId(b, S::TipActiveUntil, arg, left);
            break;
        }
        case Mode::Scheduled:
            if (!s.hasNextTransition) {
                b.Assign(i18n::Tr(s.scheduleActive ? S::TipScheduledAlways : S::TipScheduledNever));
            } else {
                SYSTEMTIME now{};
                ::GetLocalTime(&now);
                FormatWhen(s.nextTransition, now, arg, std::size(arg));
                i18n::FmtId(b, s.scheduleActive ? S::TipScheduledActiveUntil : S::TipScheduledInactiveUntil, arg);
            }
            break;
        }
    }
    CopyStr(out, cap, b.view());
}

}  // namespace status
