// Timer durations tests.
// (C) 2026 Salvatore Meschini. MIT License.
#include "test.h"

#include "core/durations.h"
#include "core/i18n.h"

#include <string_view>

using namespace durations;

TEST(durations_defaults) {
    const List d = Defaults();
    CHECK_EQ(d.count, size_t{11});
    CHECK(d.minutes[0] == 5 && d.minutes[10] == 1440);
    CHECK(IsDefault(d));
    List e = d;
    e.minutes[3] = 46;
    CHECK(!IsDefault(e));
}

TEST(durations_normalize_sorts_dedupes_and_drops_invalid) {
    List l;
    for (uint32_t v : {120u, 5u, 0u, 120u, 30u, kMaxMinutes + 1, 1u}) Append(l, v);
    // Append clamps above the maximum.
    CHECK_EQ(l.minutes[5], static_cast<uint16_t>(kMaxMinutes));
    Normalize(l);
    CHECK_EQ(l.count, size_t{5});
    const uint16_t want[] = {1, 5, 30, 120, static_cast<uint16_t>(kMaxMinutes)};
    for (size_t i = 0; i < 5; ++i) CHECK_EQ(l.minutes[i], want[i]);
    for (size_t i = 5; i < kMaxCount; ++i) CHECK_EQ(l.minutes[i], uint16_t{0});
}

TEST(durations_append_remove_limits) {
    List l;
    for (size_t i = 0; i < kMaxCount; ++i) CHECK(Append(l, static_cast<uint32_t>(i + 1)));
    CHECK(!Append(l, 99));
    RemoveAt(l, 0);
    CHECK_EQ(l.count, kMaxCount - 1);
    CHECK_EQ(l.minutes[0], uint16_t{2});
    RemoveAt(l, 100);  // out of range: ignored
    CHECK_EQ(l.count, kMaxCount - 1);
}

TEST(durations_suggest_is_unused) {
    List l = Defaults();
    const uint32_t s = Suggest(l);
    for (size_t i = 0; i < l.count; ++i) CHECK(l.minutes[i] != s);
    Append(l, s);
    CHECK(Suggest(l) != s);
}

TEST(durations_parse_and_format_roundtrip) {
    List l;
    CHECK(Parse(L" 1:30 , 0:05,24:00,0:05", l));
    CHECK_EQ(l.count, size_t{3});
    wchar_t buf[200];
    Format(l, buf, 200);
    CHECK(std::wstring_view(buf) == L"0:05,1:30,24:00");
    List back;
    CHECK(Parse(buf, back));
    CHECK(back == l);
}

TEST(durations_parse_rejects_garbage) {
    List l = Defaults();
    CHECK(!Parse(L"", l));
    CHECK(!Parse(L"0:00", l));
    CHECK(!Parse(L"5,10", l));         // no colon
    CHECK(!Parse(L"1:5", l));          // minutes need two digits
    CHECK(!Parse(L"1:60,100:00", l));  // minutes out of range, hours over 99
    CHECK(IsDefault(l));               // untouched on failure
    CHECK(Parse(L"x:yy,0:45", l));     // one valid item is enough
    CHECK(l.count == 1 && l.minutes[0] == 45);
}

TEST(durations_labels) {
    i18n::LoadEnglish();
    wchar_t buf[64];
    FormatShort(90, buf, 64);
    CHECK(std::wstring_view(buf) == L"1 h 30 min");
    FormatShort(120, buf, 64);
    CHECK(std::wstring_view(buf) == L"2 h");
    FormatShort(7, buf, 64);
    CHECK(std::wstring_view(buf) == L"7 min");
    MenuLabel(60, buf, 64);
    CHECK(std::wstring_view(buf) == L"1 hour");  // default values keep their translated wording
    MenuLabel(75, buf, 64);
    CHECK(std::wstring_view(buf) == L"1 h 15 min");
}
