// "Active until" helper tests.
// (C) 2026 Salvatore Meschini. MIT License.
#include "test.h"

#include "core/until.h"

namespace {

SYSTEMTIME Local(WORD y, WORD mo, WORD d, WORD h, WORD mi) {
    SYSTEMTIME st{};
    st.wYear = y;
    st.wMonth = mo;
    st.wDay = d;
    st.wHour = h;
    st.wMinute = mi;
    return st;
}

int Parse(const wchar_t* text, const wchar_t* am = L"AM", const wchar_t* pm = L"PM") {
    int m = -1;
    return until::ParseTimeOfDay(text, am, pm, m) ? m : -1;
}

}  // namespace

TEST(until_parse_time_of_day) {
    CHECK_EQ(Parse(L"18:00"), 18 * 60);
    CHECK_EQ(Parse(L" 9:05 "), 9 * 60 + 5);
    CHECK_EQ(Parse(L"18.30"), 18 * 60 + 30);
    CHECK_EQ(Parse(L"18h30"), 18 * 60 + 30);
    CHECK_EQ(Parse(L"18 h 30"), 18 * 60 + 30);
    CHECK_EQ(Parse(L"18h"), 18 * 60);
    CHECK_EQ(Parse(L"1800"), 18 * 60);
    CHECK_EQ(Parse(L"930"), 9 * 60 + 30);
    CHECK_EQ(Parse(L"7"), 7 * 60);
    CHECK_EQ(Parse(L"0:00"), 0);
    CHECK_EQ(Parse(L"23:59"), 23 * 60 + 59);
    // 12-hour forms, with the locale's designators or English ones.
    CHECK_EQ(Parse(L"6:30 PM"), 18 * 60 + 30);
    CHECK_EQ(Parse(L"6:30pm"), 18 * 60 + 30);
    CHECK_EQ(Parse(L"6 p.m."), 18 * 60);
    CHECK_EQ(Parse(L"6.30p"), 18 * 60 + 30);
    CHECK_EQ(Parse(L"12:15 am"), 15);
    CHECK_EQ(Parse(L"12 pm"), 12 * 60);
    CHECK_EQ(Parse(L"오후 6:30", L"오전", L"오후"), 18 * 60 + 30);  // designator first
    CHECK_EQ(Parse(L"下午6:30", L"上午", L"下午"), 18 * 60 + 30);
    CHECK_EQ(Parse(L"\x0661\x0668:\x0660\x0660"), 18 * 60);  // Arabic-Indic digits
    // Rejected.
    CHECK_EQ(Parse(L""), -1);
    CHECK_EQ(Parse(L"24:00"), -1);
    CHECK_EQ(Parse(L"18:60"), -1);
    CHECK_EQ(Parse(L"18:5"), -1);
    CHECK_EQ(Parse(L"13 pm"), -1);
    CHECK_EQ(Parse(L"0 am"), -1);
    CHECK_EQ(Parse(L"18:00:00"), -1);
    CHECK_EQ(Parse(L"abc"), -1);
    CHECK_EQ(Parse(L"6 o'clock"), -1);
    CHECK_EQ(Parse(L"12345"), -1);
}

TEST(until_days_and_occurrences) {
    const SYSTEMTIME now = Local(2026, 12, 31, 17, 30);
    SYSTEMTIME t = until::NextOccurrence(now, 18 * 60);
    CHECK(t.wYear == 2026 && t.wDay == 31 && t.wHour == 18 && t.wMinute == 0);
    t = until::NextOccurrence(now, 17 * 60 + 30);  // the current minute counts as passed
    CHECK(t.wYear == 2027 && t.wMonth == 1 && t.wDay == 1 && t.wHour == 17 && t.wMinute == 30);
    CHECK_EQ(until::DaysBetween(now, t), 1);
    t = until::DayAt(now, 28, 9 * 60);
    CHECK(t.wYear == 2027 && t.wMonth == 1 && t.wDay == 28 && t.wHour == 9 && t.wDayOfWeek == 4);  // a Thursday
    CHECK_EQ(until::DaysBetween(now, t), 28);
    CHECK_EQ(until::DaysBetween(t, now), -28);
    CHECK_EQ(until::DayAt(Local(2028, 2, 28, 0, 0), 1, 0).wDay, 29);  // leap year
}

TEST(until_steps) {
    CHECK_EQ(until::StepUp(17 * 60 + 40), 17 * 60 + 45);
    CHECK_EQ(until::StepUp(17 * 60 + 45), 18 * 60);
    CHECK_EQ(until::StepDown(17 * 60 + 40), 17 * 60 + 30);
    CHECK_EQ(until::StepDown(17 * 60 + 30), 17 * 60 + 15);
    CHECK_EQ(until::StepUp(23 * 60 + 45), 23 * 60 + 45);  // stays within the day
    CHECK_EQ(until::StepUp(23 * 60 + 50), 23 * 60 + 50);
    CHECK_EQ(until::StepDown(0), 0);
    CHECK_EQ(until::StepDown(5), 0);
}

TEST(until_utc_format) {
    uint64_t utc = 0;
    CHECK(until::ParseUtc(L"2026-12-07T08:00Z", utc));
    wchar_t text[32];
    until::FormatUtc(utc, text, 32);
    CHECK(std::wstring_view(text) == L"2026-12-07T08:00Z");
    uint64_t next = 0;
    CHECK(until::ParseUtc(L"2026-12-07T09:30Z", next));
    CHECK_EQ(next - utc, 90 * until::kTicksPerMinute);
    CHECK(!until::ParseUtc(L"2026-02-30T08:00Z", utc));
    CHECK(!until::ParseUtc(L"2026-12-07 08:00", utc));
    CHECK(!until::ParseUtc(L"2026-12-07T24:00Z", utc));
    CHECK(!until::ParseUtc(L"", utc));
    until::FormatUtc(0, text, 32);
    CHECK(text[0] == 0);
}

TEST(until_local_utc_round_trip) {
    const SYSTEMTIME local = Local(2026, 7, 15, 18, 0);  // summer time where it applies
    uint64_t utc = 0;
    CHECK(until::LocalToUtc(local, utc));
    SYSTEMTIME back{};
    CHECK(until::UtcToLocal(utc, back));
    CHECK(back.wYear == 2026 && back.wMonth == 7 && back.wDay == 15 && back.wHour == 18 && back.wMinute == 0);
}

TEST(until_recent) {
    until::Recent r;
    until::Remember(r, 18 * 60);
    until::Remember(r, 9 * 60);
    until::Remember(r, 18 * 60);  // moves to the front, no duplicate
    CHECK_EQ(int{r.count}, 2);
    CHECK_EQ(int{r.minutes[0]}, 18 * 60);
    CHECK_EQ(int{r.minutes[1]}, 9 * 60);
    until::Remember(r, 12 * 60);
    until::Remember(r, 7 * 60 + 30);  // the oldest (09:00) drops out
    wchar_t text[32];
    until::FormatRecent(r, text, 32);
    CHECK(std::wstring_view(text) == L"07:30,12:00,18:00");
    until::Recent p;
    CHECK(until::ParseRecent(text, p));
    CHECK(p == r);
    CHECK(until::ParseRecent(L"", p) && p.count == 0);
    CHECK(until::ParseRecent(L"18:00, 9:30,18:00,07:00,06:00", p));  // duplicates merged, at most three kept
    CHECK_EQ(int{p.count}, 3);
    CHECK_EQ(int{p.minutes[0]}, 18 * 60);
    CHECK_EQ(int{p.minutes[1]}, 9 * 60 + 30);
    CHECK_EQ(int{p.minutes[2]}, 7 * 60);
    CHECK(!until::ParseRecent(L"18:00,25:00", p));
    CHECK(!until::ParseRecent(L"6pm", p));
}
