// Schedule engine tests.
// (C) 2026 Salvatore Meschini. MIT License.
#include "test.h"

#include "core/schedule.h"

using namespace schedule;

namespace {

SYSTEMTIME Make(int y, int mo, int d, int h, int mi, int s = 0) {
    SYSTEMTIME st{};
    st.wYear = static_cast<WORD>(y);
    st.wMonth = static_cast<WORD>(mo);
    st.wDay = static_cast<WORD>(d);
    st.wHour = static_cast<WORD>(h);
    st.wMinute = static_cast<WORD>(mi);
    st.wSecond = static_cast<WORD>(s);
    // Normalise (fills wDayOfWeek).
    FILETIME ft{};
    ::SystemTimeToFileTime(&st, &ft);
    ::FileTimeToSystemTime(&ft, &st);
    return st;
}

bool Same(const SYSTEMTIME& a, int y, int mo, int d, int h, int mi) {
    return a.wYear == y && a.wMonth == mo && a.wDay == d && a.wHour == h && a.wMinute == mi && a.wSecond == 0;
}

// Central European Time with EU daylight saving rules.
TIME_ZONE_INFORMATION Cet() {
    TIME_ZONE_INFORMATION tz{};
    tz.Bias = -60;
    tz.StandardBias = 0;
    tz.DaylightBias = -60;
    tz.StandardDate.wMonth = 10;  // last Sunday of October, 03:00
    tz.StandardDate.wDayOfWeek = 0;
    tz.StandardDate.wDay = 5;
    tz.StandardDate.wHour = 3;
    tz.DaylightDate.wMonth = 3;  // last Sunday of March, 02:00
    tz.DaylightDate.wDayOfWeek = 0;
    tz.DaylightDate.wDay = 5;
    tz.DaylightDate.wHour = 2;
    return tz;
}

FILETIME UtcFromLocal(const SYSTEMTIME& local, const TIME_ZONE_INFORMATION& tz) {
    SYSTEMTIME utc{};
    ::TzSpecificLocalTimeToSystemTime(&tz, &local, &utc);
    FILETIME ft{};
    ::SystemTimeToFileTime(&utc, &ft);
    return ft;
}

}  // namespace

TEST(schedule_default_week) {
    WeekMask w = DefaultWeek();
    CHECK_EQ(ActiveSlotCount(w), 5 * 16);
    CHECK(IsSlotActive(w, 0, 18));   // Monday 09:00
    CHECK(!IsSlotActive(w, 0, 17));  // Monday 08:30
    CHECK(IsSlotActive(w, 4, 33));   // Friday 16:30
    CHECK(!IsSlotActive(w, 4, 34));  // Friday 17:00
    CHECK(!IsSlotActive(w, 5, 20));  // Saturday
}

TEST(schedule_default_week_for_work_days) {
    constexpr DayMask kSunToThu = 0x4F;
    WeekMask w = DefaultWeek(kSunToThu);
    CHECK_EQ(ActiveSlotCount(w), 5 * 16);
    CHECK(IsSlotActive(w, 6, 18));   // Sunday 09:00
    CHECK(IsSlotActive(w, 3, 33));   // Thursday 16:30
    CHECK(!IsSlotActive(w, 4, 20));  // Friday
    CHECK(!IsSlotActive(w, 5, 20));  // Saturday
    CHECK(DefaultWeek(0) == WeekMask{});
    CHECK_EQ(ActiveSlotCount(DefaultWeek(kEveryDay)), 7 * 16);
}

TEST(schedule_region_work_days) {
    constexpr DayMask kSunToThu = 0x4F, kSatToThu = 0x6F, kSatToWed = 0x67;
    for (const wchar_t* r :
         {L"SA", L"IL", L"EG", L"IQ", L"JO", L"KW", L"QA", L"BH", L"OM", L"YE", L"DZ", L"LY", L"SD", L"SY", L"BD"})
        CHECK_EQ(RegionWorkDays(r), kSunToThu);
    CHECK_EQ(RegionWorkDays(L"IR"), kSatToThu);
    CHECK_EQ(RegionWorkDays(L"AF"), kSatToWed);
    CHECK_EQ(RegionWorkDays(L"sa"), kSunToThu);  // case-insensitive
    CHECK_EQ(RegionWorkDays(L" IL "), kSunToThu);
    // Saturday-Sunday weekends (the UAE since 2022, Morocco, Tunisia, Lebanon), India, unknown and malformed codes.
    for (const wchar_t* r : {L"AE", L"MA", L"TN", L"LB", L"IN", L"US", L"IT", L"PK", L"MY", L"", L"S", L"SAU", L"001"})
        CHECK_EQ(RegionWorkDays(r), kMondayToFriday);
    const DayMask user = UserWorkDays();  // whatever this PC's region is, it is a plausible working week
    CHECK(user != 0 && (user & ~kEveryDay) == 0);
}

TEST(schedule_parse_format_work_days) {
    DayMask m = 0;
    CHECK(ParseWorkDays(L"Sun,Mon,Tue,Wed,Thu", m));
    CHECK_EQ(m, DayMask{0x4F});
    CHECK(ParseWorkDays(L" sat , SUN,mon ", m));
    CHECK_EQ(m, DayMask{0x61});
    CHECK(ParseWorkDays(L"Fri,Fri", m));
    CHECK_EQ(m, DayMask{0x10});
    m = 0x7F;
    CHECK(!ParseWorkDays(L"", m));
    CHECK(!ParseWorkDays(L"Mon,,Tue", m));
    CHECK(!ParseWorkDays(L"Mon,", m));
    CHECK(!ParseWorkDays(L"Monday", m));
    CHECK(!ParseWorkDays(L"1,2,3", m));
    CHECK_EQ(m, DayMask{0x7F});  // unchanged on failure
    wchar_t buf[40];
    FormatWorkDays(0x6F, buf, 40);
    CHECK(std::wstring_view(buf) == L"Mon,Tue,Wed,Thu,Sat,Sun");
    FormatWorkDays(0, buf, 40);
    CHECK(std::wstring_view(buf) == L"");
}

TEST(schedule_format_day_range) {
    const wchar_t* const names[kDays] = {L"Mon", L"Tue", L"Wed", L"Thu", L"Fri", L"Sat", L"Sun"};
    wchar_t buf[128];
    auto range = [&](DayMask days, int firstDay) {
        FormatDayRange(days, firstDay, names, buf, 128);
        return std::wstring_view(buf);
    };
    constexpr int kMon = 0, kSat = 5, kSun = 6;
    CHECK(range(kMondayToFriday, kMon) == L"Mon–Fri");
    CHECK(range(kMondayToFriday, kSun) == L"Mon–Fri");
    CHECK(range(0x4F, kSun) == L"Sun–Thu");
    CHECK(range(0x4F, kMon) == L"Sun–Thu");  // the run wraps around the end of a Monday-first week
    CHECK(range(0x6F, kSat) == L"Sat–Thu");
    CHECK(range(0x67, kMon) == L"Sat–Wed");
    CHECK(range(kEveryDay, kSat) == L"Sat–Fri");
    CHECK(range(kEveryDay, kMon) == L"Mon–Sun");
    CHECK(range(0x10, kMon) == L"Fri");
    CHECK(range(0x0B, kMon) == L"Mon–Tue, Thu");
    CHECK(range(0x55, kMon) == L"Mon, Wed, Fri, Sun");  // separate runs stay in week order
    CHECK(range(0x55, kSun) == L"Sun–Mon, Wed, Fri");
    CHECK(range(0x63, kMon) == L"Sat–Tue");  // one run across the end of the week
    CHECK(range(0x41, kSun) == L"Sun–Mon");
    CHECK(range(0, kMon) == L"");
}

TEST(schedule_parse_format_roundtrip) {
    uint64_t m = 0;
    CHECK(ParseDay(L"08:30-12:00,13:00-17:30", m));
    wchar_t buf[400];
    FormatDay(m, buf, 400);
    CHECK(std::wstring_view(buf) == L"08:30-12:00,13:00-17:30");
    CHECK(ParseDay(L"", m));
    CHECK_EQ(m, uint64_t{0});
    CHECK(ParseDay(L"00:00-24:00", m));
    CHECK_EQ(m, kAllSlots);
    FormatDay(m, buf, 400);
    CHECK(std::wstring_view(buf) == L"00:00-24:00");
    CHECK(ParseDay(L" 09:00 - 10:00 , 09:30-11:00 ", m));  // overlapping ranges merge
    FormatDay(m, buf, 400);
    CHECK(std::wstring_view(buf) == L"09:00-11:00");
}

TEST(schedule_parse_rejects_bad_input) {
    uint64_t m = 0;
    CHECK(!ParseDay(L"09:15-10:00", m));  // not on a 30-minute boundary
    CHECK(!ParseDay(L"10:00-09:00", m));
    CHECK(!ParseDay(L"09:00", m));
    CHECK(!ParseDay(L"24:30-25:00", m));
    CHECK(!ParseDay(L"24:00-24:00", m));
    CHECK(!ParseDay(L"9-10", m));
    CHECK(!ParseDay(L"09:00-10:00,,11:00-12:00", m));
    CHECK(!ParseDay(L"aa:bb-cc:dd", m));
}

TEST(schedule_is_active_at) {
    WeekMask w = DefaultWeek();
    CHECK(IsActiveAt(w, Make(2026, 12, 7, 9, 0)));  // Monday
    CHECK(IsActiveAt(w, Make(2026, 12, 7, 16, 59)));
    CHECK(!IsActiveAt(w, Make(2026, 12, 7, 17, 0)));
    CHECK(!IsActiveAt(w, Make(2026, 12, 6, 12, 0)));  // Sunday
}

TEST(schedule_next_transition_same_day) {
    WeekMask w = DefaultWeek();
    SYSTEMTIME t{};
    CHECK(NextTransition(w, Make(2026, 12, 7, 8, 10, 42), t));  // Monday 08:10:42 -> 09:00
    CHECK(Same(t, 2026, 12, 7, 9, 0));
    CHECK(NextTransition(w, Make(2026, 12, 7, 9, 0), t));  // -> 17:00
    CHECK(Same(t, 2026, 12, 7, 17, 0));
}

TEST(schedule_next_transition_across_midnight_and_weekend) {
    WeekMask w = DefaultWeek();
    SYSTEMTIME t{};
    CHECK(NextTransition(w, Make(2026, 12, 7, 23, 45), t));  // Monday night -> Tuesday 09:00
    CHECK(Same(t, 2026, 12, 8, 9, 0));
    CHECK(NextTransition(w, Make(2026, 12, 11, 17, 0), t));  // Friday 17:00 -> Monday 09:00
    CHECK(Same(t, 2026, 12, 14, 9, 0));

    WeekMask night;
    CHECK(ParseDay(L"22:00-24:00", night.days[0]));
    CHECK(ParseDay(L"00:00-06:00", night.days[1]));
    CHECK(NextTransition(night, Make(2026, 12, 7, 23, 0), t));  // Monday 23:00 -> Tuesday 06:00 (run spans midnight)
    CHECK(Same(t, 2026, 12, 8, 6, 0));
}

TEST(schedule_next_transition_week_wrap) {
    WeekMask w;
    CHECK(ParseDay(L"10:00-11:00", w.days[0]));  // Monday only
    SYSTEMTIME t{};
    CHECK(NextTransition(w, Make(2026, 12, 7, 11, 0), t));  // Monday 11:00 -> next Monday 10:00
    CHECK(Same(t, 2026, 12, 14, 10, 0));
    CHECK(NextTransition(w, Make(2026, 12, 13, 23, 59), t));  // Sunday -> Monday 10:00
    CHECK(Same(t, 2026, 12, 14, 10, 0));
    CHECK(NextTransition(w, Make(2026, 12, 31, 12, 0), t));  // Thursday 31 Dec -> Monday 4 Jan (year wrap)
    CHECK(Same(t, 2027, 1, 4, 10, 0));
}

TEST(schedule_all_on_all_off) {
    SYSTEMTIME t{};
    CHECK(!NextTransition(WeekMask{}, Make(2026, 12, 7, 12, 0), t));
    CHECK(!NextTransition(AllWeek(), Make(2026, 12, 7, 12, 0), t));
    CHECK(IsEmpty(WeekMask{}));
    CHECK(IsFull(AllWeek()));
    CHECK(IsActiveAt(AllWeek(), Make(2026, 12, 6, 3, 30)));
}

TEST(schedule_dst_spring_forward) {
    // 29 March 2026: clocks go from 02:00 to 03:00 in CET/CEST.
    TIME_ZONE_INFORMATION tz = Cet();
    WeekMask w;
    CHECK(ParseDay(L"01:00-04:00", w.days[6]));  // Sunday
    SYSTEMTIME t{};
    SYSTEMTIME now = Make(2026, 3, 29, 1, 30);
    CHECK(NextTransition(w, now, t));
    CHECK(Same(t, 2026, 3, 29, 4, 0));
    // 01:30 CET -> 04:00 CEST is 1.5 hours of real time, not 2.5.
    CHECK_EQ(MsUntilLocal(UtcFromLocal(now, tz), t, &tz), int64_t{90} * 60 * 1000);
}

TEST(schedule_dst_fall_back) {
    // 25 October 2026: clocks go from 03:00 back to 02:00.
    TIME_ZONE_INFORMATION tz = Cet();
    WeekMask w;
    CHECK(ParseDay(L"01:00-05:00", w.days[6]));
    SYSTEMTIME t{};
    SYSTEMTIME now = Make(2026, 10, 25, 1, 0);
    CHECK(NextTransition(w, now, t));
    CHECK(Same(t, 2026, 10, 25, 5, 0));
    CHECK_EQ(MsUntilLocal(UtcFromLocal(now, tz), t, &tz), int64_t{5} * 60 * 60 * 1000);
}

TEST(schedule_slot_helpers) {
    WeekMask w;
    SetSlot(w, 2, 47, true);
    CHECK(IsSlotActive(w, 2, 47));
    SetSlot(w, 2, 47, false);
    CHECK(IsEmpty(w));
    SetSlot(w, 9, 0, true);  // out of range: ignored
    SetSlot(w, 0, 48, true);
    CHECK(IsEmpty(w));
}
