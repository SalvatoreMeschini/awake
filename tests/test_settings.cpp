// Settings model tests.
// (C) 2026 Salvatore Meschini. MIT License.
#include "test.h"

#include "core/ini.h"
#include "core/settings.h"

#include <cstring>

namespace {

void Read(const char* text, Settings& s) {
    ini::Document d;
    d.Parse({reinterpret_cast<const uint8_t*>(text), std::strlen(text)}, {nullptr});
    ReadSettings(d, s);
}

}  // namespace

TEST(settings_defaults) {
    Settings s;
    CHECK(!s.firstRunDone);
    CHECK(s.mode == Mode::Active);
    CHECK(s.method == Method::Input);
    CHECK(s.key.vk == VK_F15 && !s.key.mouse);
    CHECK(!s.fullKeyPress);
    CHECK_EQ(s.idleSeconds, 50);
    CHECK(!s.pauseWhenLocked && !s.onlyOnAc);
    CHECK(s.theme == Theme::System);
    CHECK(s.language[0] == 0);  // detected on first run
    CHECK(s.week == schedule::DefaultWeek());
    CHECK_EQ(s.workDays, schedule::DayMask{0});  // follows the Windows region
    CHECK(durations::IsDefault(s.durations));
    CHECK(!s.settingsPos.valid);
}

TEST(settings_read_values) {
    Settings s;
    Read(
        "[Awake]\nFirstRunDone=1\n[General]\nLanguage=it\nTheme=Dark\n[KeepAwake]\nMode=Scheduled   ; comment\n"
        "Method=Both\nKey=F20\nFullKeyPress=1\nIdleSeconds=120\nPauseWhenLocked=1\nOnlyOnAC=1\n"
        "Durations=0:10, 1:30,0:10,bad,0:00,99:59,100:00\n"
        "[Schedule]\nMon=08:30-12:00,13:00-17:30\nSun=00:00-24:00\n[Windows]\nSettingsPos=-100,200,900,500\n",
        s);
    CHECK(s.firstRunDone);
    CHECK(std::wstring_view(s.language) == L"it");
    CHECK(s.theme == Theme::Dark);
    CHECK(s.mode == Mode::Scheduled);
    CHECK(s.method == Method::Both);
    CHECK(s.key.vk == VK_F20 && !s.key.mouse);
    CHECK(s.fullKeyPress);
    CHECK_EQ(s.idleSeconds, 120);
    CHECK(s.pauseWhenLocked && s.onlyOnAc);
    CHECK_EQ(schedule::ActiveSlotCount(s.week), 7 + 9 + 48);  // Tue-Sat missing -> empty
    CHECK(s.settingsPos.valid && s.settingsPos.x == -100 && s.settingsPos.y == 200);
    CHECK(s.settingsPos.w == 900 && s.settingsPos.h == 500);
    // Invalid items are skipped, duplicates merged, the result sorted.
    CHECK_EQ(s.durations.count, size_t{3});
    CHECK(s.durations.minutes[0] == 10 && s.durations.minutes[1] == 90 && s.durations.minutes[2] == 99 * 60 + 59);
}

TEST(settings_clamping_and_garbage) {
    Settings s;
    Read(
        "[General]\nLanguage=../../evil\nTheme=Purple\n[KeepAwake]\nMode=ActiveFor\nMethod=Magic\nKey=0x5B\n"
        "FullKeyPress=maybe\nIdleSeconds=5\nPauseWhenLocked=2\n[Schedule]\nMon=garbage\n[Windows]\nSettingsPos=1\n"
        "[KeepAwake]\nDurations=0:00,nonsense\n",
        s);
    Settings def;
    CHECK(s.language[0] == 0);
    CHECK(s.theme == def.theme);
    CHECK(s.mode == Mode::Active);
    CHECK(s.method == Method::Input);
    CHECK(s.key == def.key);  // 0x5B is the Windows key
    CHECK(!s.fullKeyPress);
    CHECK_EQ(s.idleSeconds, 50);
    CHECK(!s.pauseWhenLocked);
    CHECK(schedule::IsSlotActive(s.week, 0, 18));  // invalid Monday keeps the default
    CHECK(!s.settingsPos.valid);
    CHECK(durations::IsDefault(s.durations));   // nothing valid: the defaults stay
    Read("[Windows]\nSettingsPos=30,40\n", s);  // the older "x,y" form
    CHECK(s.settingsPos.valid && s.settingsPos.x == 30 && s.settingsPos.w == 0);
    Read("[KeepAwake]\nIdleSeconds=591\n", s);
    CHECK_EQ(s.idleSeconds, 50);
    Read("[KeepAwake]\nIdleSeconds=590\n", s);
    CHECK_EQ(s.idleSeconds, 590);
}

TEST(settings_switch_spellings) {
    Settings s;
    Read("[KeepAwake]\nFullKeyPress=true\nPauseWhenLocked=YES\nOnlyOnAC=on\n", s);
    CHECK(s.fullKeyPress && s.pauseWhenLocked && s.onlyOnAc);
    Read("[KeepAwake]\nFullKeyPress=false\nPauseWhenLocked=no\nOnlyOnAC=Off\n", s);
    CHECK(!s.fullKeyPress && !s.pauseWhenLocked && !s.onlyOnAc);
    Read("[KeepAwake]\nFullKeyPress=1\nPauseWhenLocked=1\nOnlyOnAC=1\n", s);
    Read("[KeepAwake]\nFullKeyPress=0\nPauseWhenLocked=0\nOnlyOnAC=0\n", s);
    CHECK(!s.fullKeyPress && !s.pauseWhenLocked && !s.onlyOnAc);
    // Names are not case-sensitive.
    Read("[KeepAwake]\nMode=off\nMethod=powerrequest\nKey=mousenudge\n[General]\nTheme=LIGHT\n", s);
    CHECK(s.mode == Mode::Off && s.method == Method::PowerRequest && s.key.mouse && s.theme == Theme::Light);
    Read("[KeepAwake]\nMethod=systemonly\n", s);
    CHECK(s.method == Method::SystemOnly);
}

TEST(settings_until_roundtrip) {
    Settings a;
    CHECK(until::ParseUtc(L"2026-12-07T08:00Z", a.activeUntil));
    until::Remember(a.recentUntil, 9 * 60);
    until::Remember(a.recentUntil, 18 * 60);
    ini::Writer w;
    WriteSettings(a, w);
    ini::Document d;
    auto bytes = w.Bytes();
    CHECK(d.Parse({reinterpret_cast<const uint8_t*>(bytes.data()), bytes.size()}, {nullptr}));
    Settings b;
    ReadSettings(d, b);
    CHECK_EQ(b.activeUntil, a.activeUntil);
    CHECK(b.recentUntil == a.recentUntil);
    // Nothing is written when there is nothing to remember, and garbage is ignored.
    Settings plain, c;
    CHECK(plain.activeUntil == 0 && plain.recentUntil.count == 0);
    Read("[KeepAwake]\nActiveUntil=tomorrow\nRecentUntil=lunch\n", c);
    CHECK(c.activeUntil == 0 && c.recentUntil.count == 0);
}

TEST(settings_method_roundtrip) {
    for (Method m : {Method::Input, Method::PowerRequest, Method::Both, Method::SystemOnly}) {
        Settings a;
        a.method = m;
        ini::Writer w;
        WriteSettings(a, w);
        ini::Document d;
        auto bytes = w.Bytes();
        CHECK(d.Parse({reinterpret_cast<const uint8_t*>(bytes.data()), bytes.size()}, {nullptr}));
        Settings b;
        b.method = m == Method::Input ? Method::Both : Method::Input;  // must be overwritten
        ReadSettings(d, b);
        CHECK(b.method == m);
    }
    CHECK(UsesInput(Method::Input) && UsesInput(Method::Both));
    CHECK(!UsesInput(Method::PowerRequest) && !UsesInput(Method::SystemOnly));
}

TEST(settings_roundtrip) {
    Settings a;
    a.firstRunDone = true;
    CopyStr(a.language, 24, L"zh-Hant");
    a.theme = Theme::Light;
    a.mode = Mode::Off;
    a.method = Method::PowerRequest;
    a.key = {0x7E, false};
    a.fullKeyPress = true;
    a.idleSeconds = 33;
    a.pauseWhenLocked = true;
    a.onlyOnAc = true;
    a.week = schedule::WeekMask{};
    schedule::SetSlot(a.week, 6, 47, true);
    a.settingsPos = {-5, -6, 700, 400, true};
    a.durations = durations::List{};
    durations::Append(a.durations, 7);
    durations::Append(a.durations, 125);

    ini::Writer w;
    WriteSettings(a, w);
    ini::Document d;
    auto bytes = w.Bytes();
    CHECK(d.Parse({reinterpret_cast<const uint8_t*>(bytes.data()), bytes.size()}, {nullptr}));
    Settings b;
    ReadSettings(d, b);
    CHECK(b.firstRunDone);
    CHECK(std::wstring_view(b.language) == L"zh-Hant");
    CHECK(b.theme == Theme::Light);
    CHECK(b.mode == Mode::Off);
    CHECK(b.method == Method::PowerRequest);
    CHECK(b.key == a.key);
    CHECK(b.fullKeyPress && b.idleSeconds == 33 && b.pauseWhenLocked && b.onlyOnAc);
    CHECK(b.week == a.week);
    CHECK(b.settingsPos.valid && b.settingsPos.x == -5 && b.settingsPos.h == 400);
    CHECK(b.durations == a.durations);
    // Default durations are not written, so a future default list reaches users who never changed it.
    Settings plain;
    ini::Writer w3;
    WriteSettings(plain, w3);
    const auto b3 = w3.Bytes();
    CHECK(std::string_view(b3.data(), b3.size()).find("Durations") == std::string_view::npos);

    a.key = {VK_F15, true};
    ini::Writer w2;
    WriteSettings(a, w2);
    ini::Document d2;
    auto b2 = w2.Bytes();
    d2.Parse({reinterpret_cast<const uint8_t*>(b2.data()), b2.size()}, {nullptr});
    Settings c;
    ReadSettings(d2, c);
    CHECK(c.key.mouse);
}

TEST(settings_key_validation) {
    for (uint32_t vk = 0x01; vk <= 0x06; ++vk) CHECK(!IsKeyAllowed(vk));
    CHECK(!IsKeyAllowed(0x00));
    CHECK(!IsKeyAllowed(0xFF));
    CHECK(!IsKeyAllowed(VK_LWIN) && !IsKeyAllowed(VK_RWIN));
    CHECK(!IsKeyAllowed(VK_MENU) && !IsKeyAllowed(VK_LMENU) && !IsKeyAllowed(VK_RMENU));
    CHECK(!IsKeyAllowed(VK_SHIFT) && !IsKeyAllowed(VK_CONTROL));
    CHECK(!IsKeyAllowed(VK_CAPITAL) && !IsKeyAllowed(VK_NUMLOCK) && !IsKeyAllowed(VK_SCROLL));
    CHECK(!IsKeyAllowed(VK_SNAPSHOT) && !IsKeyAllowed(VK_SLEEP) && !IsKeyAllowed(VK_PAUSE) && !IsKeyAllowed(VK_APPS));
    CHECK(!IsKeyAllowed(VK_LSHIFT) && !IsKeyAllowed(VK_RCONTROL));
    CHECK(!IsKeyAllowed(VK_KANA) && !IsKeyAllowed(VK_KANJI) && !IsKeyAllowed(VK_CONVERT) &&
          !IsKeyAllowed(VK_NONCONVERT) && !IsKeyAllowed(VK_MODECHANGE) && !IsKeyAllowed(VK_PACKET));
    CHECK(!IsKeyAllowed(VK_VOLUME_MUTE) && !IsKeyAllowed(VK_MEDIA_PLAY_PAUSE) && !IsKeyAllowed(VK_BROWSER_HOME));
    CHECK(!IsKeyAllowed(VK_LAUNCH_APP2));
    for (uint32_t vk = VK_F13; vk <= VK_F24; ++vk) CHECK(IsKeyAllowed(vk));
    CHECK(IsKeyAllowed(0x7E));
    CHECK(IsKeyAllowed(0xE8));

    KeySpec k;
    CHECK(ParseKey(L"F13", k) && k.vk == VK_F13);
    CHECK(ParseKey(L"f24", k) && k.vk == VK_F24);
    CHECK(!ParseKey(L"F12", k));
    CHECK(!ParseKey(L"F25", k));
    CHECK(ParseKey(L"0x7e", k) && k.vk == 0x7E);
    CHECK(!ParseKey(L"0x01", k));
    CHECK(!ParseKey(L"0x13", k));  // Pause
    CHECK(!ParseKey(L"0x100", k));
    CHECK(ParseKey(L"mousenudge", k) && k.mouse);
    wchar_t buf[16];
    FormatKey({0x0A, false}, buf, 16);
    CHECK(std::wstring_view(buf) == L"0x0A");
    FormatKey({VK_F15, false}, buf, 16);
    CHECK(std::wstring_view(buf) == L"F15");
}

TEST(settings_work_days) {
    constexpr schedule::DayMask kSunToThu = 0x4F;

    // The caller presets the week for the user's region; a file without day keys keeps it.
    Settings s;
    s.week = schedule::DefaultWeek(kSunToThu);
    Read("[Awake]\nFirstRunDone=1\n", s);
    CHECK(s.week == schedule::DefaultWeek(kSunToThu));
    CHECK_EQ(s.workDays, schedule::DayMask{0});

    // WorkDays overrides the region, and is the base for day keys with invalid values.
    Settings o;
    Read("[Schedule]\nWorkDays=sun, Mon,Tue,Wed,THU\n", o);
    CHECK_EQ(o.workDays, kSunToThu);
    CHECK(o.week == schedule::DefaultWeek(kSunToThu));
    CHECK_EQ(EffectiveWorkDays(o), kSunToThu);
    Settings p;
    Read("[Schedule]\nWorkDays=Sun,Mon,Tue,Wed,Thu\nSun=garbage\nMon=10:00-11:00\n", p);
    CHECK(schedule::IsSlotActive(p.week, 6, 18));   // invalid Sunday keeps the Sunday-Thursday default
    CHECK(!schedule::IsSlotActive(p.week, 0, 18));  // Monday as given
    CHECK(!schedule::IsSlotActive(p.week, 1, 18));  // Tuesday missing -> empty
    CHECK_EQ(schedule::ActiveSlotCount(p.week), 16 + 2);

    // An invalid list is ignored.
    Settings q;
    Read("[Schedule]\nWorkDays=Mon,Funday\n", q);
    CHECK_EQ(q.workDays, schedule::DayMask{0});
    CHECK(q.week == schedule::DefaultWeek());

    // Written only when set; round-trips.
    ini::Writer w;
    WriteSettings(o, w);
    const auto bytes = w.Bytes();
    CHECK(std::string_view(bytes.data(), bytes.size()).find("WorkDays=Mon,Tue,Wed,Thu,Sun") != std::string_view::npos);
    ini::Document d;
    CHECK(d.Parse({reinterpret_cast<const uint8_t*>(bytes.data()), bytes.size()}, {nullptr}));
    Settings r;
    ReadSettings(d, r);
    CHECK_EQ(r.workDays, kSunToThu);
    CHECK(r.week == o.week);
    Settings plain;
    ini::Writer w2;
    WriteSettings(plain, w2);
    const auto b2 = w2.Bytes();
    CHECK(std::string_view(b2.data(), b2.size()).find("WorkDays") == std::string_view::npos);
}
