// Status text.
// (C) 2026 Salvatore Meschini. MIT License.
#include "app/status_text.h"

#include "core/durations.h"
#include "core/i18n.h"
#include "util/wstr.h"

namespace status {

void FormatRemaining(uint64_t ms, wchar_t* out, size_t cap) {
    uint64_t minutes = (ms + 59999) / 60000;
    if (minutes == 0) minutes = 1;
    if (minutes > 0xFFFFFFFFu) minutes = 0xFFFFFFFFu;
    durations::FormatShort(static_cast<uint32_t>(minutes), out, cap);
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
