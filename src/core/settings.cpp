// Settings model and INI (de)serialisation.
// (C) 2026 Salvatore Meschini. MIT License.
#include "core/settings.h"

#include "core/i18n.h"
#include "core/ini.h"

namespace {

constexpr const wchar_t* kDayKeys[schedule::kDays] = {L"Mon", L"Tue", L"Wed", L"Thu", L"Fri", L"Sat", L"Sun"};

bool ReadBool(const ini::Document& doc, const wchar_t* sec, const wchar_t* key, bool& out) {
    const wchar_t* v = doc.Get(sec, key);
    if (!v) return false;
    std::wstring_view t = Trim(v);
    if (t == L"1" || EqualsI(t, L"true") || EqualsI(t, L"yes") || EqualsI(t, L"on")) out = true;
    else if (t == L"0" || EqualsI(t, L"false") || EqualsI(t, L"no") || EqualsI(t, L"off")) out = false;
    else return false;
    return true;
}

// Parses exactly 'count' comma-separated integers.
bool ParseInts(std::wstring_view s, int* out, int count) {
    for (int i = 0; i < count; ++i) {
        const size_t comma = s.find(L',');
        std::wstring_view part = Trim(s.substr(0, comma));
        int32_t v = 0;
        if (!ParseInt(part, -100000, 100000, v)) return false;
        out[i] = v;
        if (i + 1 < count) {
            if (comma == std::wstring_view::npos) return false;
            s = s.substr(comma + 1);
        } else if (comma != std::wstring_view::npos) {
            return false;
        }
    }
    return true;
}

}  // namespace

schedule::DayMask EffectiveWorkDays(const Settings& s) { return s.workDays ? s.workDays : schedule::UserWorkDays(); }

bool IsPresetKey(uint8_t vk) { return vk >= VK_F13 && vk <= VK_F24; }

bool IsKeyAllowed(uint32_t vk) {
    if (vk < 0x01 || vk > 0xFE) return false;
    if (vk <= 0x06) return false;  // mouse buttons and VK_CANCEL
    switch (vk) {
    case VK_SHIFT:
    case VK_CONTROL:
    case VK_MENU:
    case VK_LSHIFT:
    case VK_RSHIFT:
    case VK_LCONTROL:
    case VK_RCONTROL:
    case VK_LMENU:
    case VK_RMENU:
    case VK_LWIN:
    case VK_RWIN:
    case VK_APPS:
    case VK_CAPITAL:
    case VK_NUMLOCK:
    case VK_SCROLL:
    case VK_SNAPSHOT:
    case VK_SLEEP:
    case VK_PAUSE:
    case VK_KANA:  // also VK_HANGUL: IME mode switches
    case VK_JUNJA:
    case VK_FINAL:
    case VK_KANJI:  // also VK_HANJA
    case VK_CONVERT:
    case VK_NONCONVERT:
    case VK_ACCEPT:
    case VK_MODECHANGE:
    case VK_PACKET: return false;
    default: break;
    }
    if (vk >= VK_BROWSER_BACK && vk <= VK_LAUNCH_APP2) return false;  // browser, volume, media and launch keys
    return true;
}

bool ParseKey(std::wstring_view text, KeySpec& out) {
    text = Trim(text);
    if (EqualsI(text, L"MouseNudge")) {
        out = {VK_F15, true};
        return true;
    }
    if (text.size() >= 2 && (text[0] == L'F' || text[0] == L'f') && text[1] >= L'1' && text[1] <= L'9') {
        uint32_t n = 0;
        if (ParseUInt(text.substr(1), 24, n) && n >= 13 && n <= 24) {
            out = {static_cast<uint8_t>(VK_F13 + (n - 13)), false};
            return true;
        }
        return false;
    }
    if (text.size() > 2 && text[0] == L'0' && (text[1] == L'x' || text[1] == L'X')) {
        uint32_t v = 0;
        if (ParseHex(text, 0xFF, v) && IsKeyAllowed(v)) {
            out = {static_cast<uint8_t>(v), false};
            return true;
        }
    }
    return false;
}

void FormatKey(const KeySpec& key, wchar_t* out, size_t cap) {
    WBuf<16> b;
    if (key.mouse) b.Assign(L"MouseNudge");
    else if (IsPresetKey(key.vk)) b.Assign(L"F").AppendUInt(static_cast<uint64_t>(key.vk - VK_F13 + 13));
    else b.Assign(L"0x").AppendHex(key.vk, 2);
    CopyStr(out, cap, b.view());
}

void ReadSettings(const ini::Document& doc, Settings& s) {
    ReadBool(doc, L"Awake", L"FirstRunDone", s.firstRunDone);

    if (const wchar_t* v = doc.Get(L"General", L"Language")) {
        std::wstring_view code = Trim(v);
        if (i18n::IsValidCode(code)) CopyStr(s.language, std::size(s.language), code);
    }
    if (const wchar_t* v = doc.Get(L"General", L"Theme")) {
        std::wstring_view t = Trim(v);
        if (EqualsI(t, L"System")) s.theme = Theme::System;
        else if (EqualsI(t, L"Light")) s.theme = Theme::Light;
        else if (EqualsI(t, L"Dark")) s.theme = Theme::Dark;
    }

    if (const wchar_t* v = doc.Get(L"KeepAwake", L"Mode")) {
        std::wstring_view t = Trim(v);
        if (EqualsI(t, L"Off")) s.mode = Mode::Off;
        else if (EqualsI(t, L"Active")) s.mode = Mode::Active;
        else if (EqualsI(t, L"Scheduled")) s.mode = Mode::Scheduled;
    }
    if (const wchar_t* v = doc.Get(L"KeepAwake", L"Method")) {
        std::wstring_view t = Trim(v);
        if (EqualsI(t, L"Input")) s.method = Method::Input;
        else if (EqualsI(t, L"PowerRequest")) s.method = Method::PowerRequest;
        else if (EqualsI(t, L"Both")) s.method = Method::Both;
        else if (EqualsI(t, L"SystemOnly")) s.method = Method::SystemOnly;
    }
    if (const wchar_t* v = doc.Get(L"KeepAwake", L"Key")) {
        KeySpec k;
        if (ParseKey(v, k)) s.key = k;
    }
    ReadBool(doc, L"KeepAwake", L"FullKeyPress", s.fullKeyPress);
    if (const wchar_t* v = doc.Get(L"KeepAwake", L"IdleSeconds")) {
        int32_t n = 0;
        if (ParseInt(Trim(v), kIdleMin, kIdleMax, n)) s.idleSeconds = n;
    }
    ReadBool(doc, L"KeepAwake", L"PauseWhenLocked", s.pauseWhenLocked);
    ReadBool(doc, L"KeepAwake", L"OnlyOnAC", s.onlyOnAc);
    if (const wchar_t* v = doc.Get(L"KeepAwake", L"Durations")) durations::Parse(v, s.durations);
    if (const wchar_t* v = doc.Get(L"KeepAwake", L"ActiveUntil")) {
        uint64_t utc = 0;
        if (until::ParseUtc(v, utc)) s.activeUntil = utc;
    }
    if (const wchar_t* v = doc.Get(L"KeepAwake", L"RecentUntil")) until::ParseRecent(v, s.recentUntil);

    if (doc.HasSection(L"Schedule")) {
        if (const wchar_t* v = doc.Get(L"Schedule", L"WorkDays")) {
            schedule::DayMask days = 0;
            if (schedule::ParseWorkDays(v, days)) {
                s.workDays = days;
                s.week = schedule::DefaultWeek(days);
            }
        }
        // Day keys replace the default week (the caller presets it for the user's region); a missing day is empty
        // and a day with an invalid value keeps its default.
        bool anyDay = false;
        for (const wchar_t* key : kDayKeys) anyDay = anyDay || doc.Get(L"Schedule", key) != nullptr;
        if (anyDay) {
            schedule::WeekMask w = s.week;
            for (int d = 0; d < schedule::kDays; ++d) {
                const wchar_t* v = doc.Get(L"Schedule", kDayKeys[d]);
                uint64_t mask = 0;
                if (!v) w.days[static_cast<size_t>(d)] = 0;
                else if (schedule::ParseDay(v, mask)) w.days[static_cast<size_t>(d)] = mask;
            }
            s.week = w;
        }
    }

    if (const wchar_t* v = doc.Get(L"Windows", L"SettingsPos")) {
        // "x,y,w,h" (older files: "x,y").
        int a[4];
        if (ParseInts(v, a, 4) && a[2] > 0 && a[3] > 0 && a[2] < 20000 && a[3] < 20000)
            s.settingsPos = {a[0], a[1], a[2], a[3], true};
        else if (ParseInts(v, a, 2)) s.settingsPos = {a[0], a[1], 0, 0, true};
    }
}

void WriteSettings(const Settings& s, ini::Writer& w) {
    w.Comment(L"Awake settings (UTF-8)");
    w.Section(L"Awake");
    w.Value(L"SchemaVersion", L"1");
    w.Value(L"FirstRunDone", s.firstRunDone ? L"1" : L"0");
    w.Blank();

    w.Section(L"General");
    w.Value(L"Language", s.language[0] ? s.language : L"en");
    w.Value(L"Theme", s.theme == Theme::Light ? L"Light" : s.theme == Theme::Dark ? L"Dark" : L"System");
    w.Blank();

    w.Section(L"KeepAwake");
    w.Value(L"Mode", s.mode == Mode::Off ? L"Off" : s.mode == Mode::Scheduled ? L"Scheduled" : L"Active");
    w.Value(L"Method", s.method == Method::PowerRequest ? L"PowerRequest"
                       : s.method == Method::Both       ? L"Both"
                       : s.method == Method::SystemOnly ? L"SystemOnly"
                                                        : L"Input");
    wchar_t key[16];
    FormatKey(s.key, key, std::size(key));
    w.Value(L"Key", key);
    w.Value(L"FullKeyPress", s.fullKeyPress ? L"1" : L"0");
    WBuf<16> idle;
    idle.AppendInt(s.idleSeconds);
    w.Value(L"IdleSeconds", idle);
    w.Value(L"PauseWhenLocked", s.pauseWhenLocked ? L"1" : L"0");
    w.Value(L"OnlyOnAC", s.onlyOnAc ? L"1" : L"0");
    if (!durations::IsDefault(s.durations)) {
        // Written only when changed, so a future default list reaches users who never customised it.
        wchar_t list[durations::kMaxCount * 8 + 8];
        durations::Format(s.durations, list, std::size(list));
        w.Value(L"Durations", list);
    }
    if (s.activeUntil) {
        wchar_t when[24];
        until::FormatUtc(s.activeUntil, when, std::size(when));
        w.Value(L"ActiveUntil", when);
    }
    if (s.recentUntil.count) {
        wchar_t recent[32];
        until::FormatRecent(s.recentUntil, recent, std::size(recent));
        w.Value(L"RecentUntil", recent);
    }
    w.Blank();

    w.Section(L"Schedule");
    w.Comment(L"Days are listed Monday first; the planner follows the locale's first day of the week.");
    if (s.workDays) {
        // Written only when set, so the working days keep following the Windows region otherwise.
        wchar_t days[40];
        schedule::FormatWorkDays(s.workDays, days, std::size(days));
        w.Value(L"WorkDays", days);
    }
    for (int d = 0; d < schedule::kDays; ++d) {
        wchar_t day[400];
        schedule::FormatDay(s.week.days[static_cast<size_t>(d)], day, std::size(day));
        w.Value(kDayKeys[d], day);
    }
    w.Blank();

    w.Section(L"Windows");
    if (s.settingsPos.valid) {
        WBuf<64> b;
        b.AppendInt(s.settingsPos.x).Append(L',').AppendInt(s.settingsPos.y).Append(L',');
        b.AppendInt(s.settingsPos.w).Append(L',').AppendInt(s.settingsPos.h);
        w.Value(L"SettingsPos", b);
    }
}
