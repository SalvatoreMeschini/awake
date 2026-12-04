// Mode state machine tests.
// (C) 2026 Salvatore Meschini. MIT License.
#include "test.h"

#include "core/mode.h"

namespace {
constexpr uint64_t kMin = 60000;
}

TEST(mode_timed_returns_to_previous) {
    ModeMachine m;
    m.Restore(Mode::Scheduled);
    CHECK(m.ClickTimed(Mode::ActiveFor, 30, 1000));
    CHECK(m.Current() == Mode::ActiveFor);
    CHECK(m.Persistent() == Mode::Scheduled);
    CHECK_EQ(m.RemainingMs(1000), 30 * kMin);
    CHECK(!m.Update(1000 + 30 * kMin - 1));
    CHECK(m.Update(1000 + 30 * kMin));
    CHECK(m.Current() == Mode::Scheduled);
}

TEST(mode_chained_timed_keeps_original_previous) {
    ModeMachine m;
    m.Restore(Mode::Active);
    m.ClickTimed(Mode::InactiveFor, 15, 0);
    m.ClickTimed(Mode::ActiveFor, 60, 5 * kMin);
    m.ClickTimed(Mode::ActiveFor, 120, 6 * kMin);  // a different duration restarts the timer
    CHECK(m.Current() == Mode::ActiveFor);
    CHECK_EQ(m.TimedMinutes(), uint32_t{120});
    CHECK(m.Persistent() == Mode::Active);
    m.Update(6 * kMin + 120 * kMin);
    CHECK(m.Current() == Mode::Active);
}

TEST(mode_expired_during_sleep_applies_on_resume) {
    ModeMachine m;
    m.Restore(Mode::Off);
    m.ClickTimed(Mode::ActiveFor, 60, 0);
    // The PC slept for three hours; GetTickCount64 kept counting, so the next evaluation ends the timer.
    CHECK(m.Update(3 * 60 * kMin));
    CHECK(m.Current() == Mode::Off);
    CHECK_EQ(m.RemainingMs(3 * 60 * kMin), uint64_t{0});
}

TEST(mode_unchecking_goes_off) {
    ModeMachine m;
    m.Restore(Mode::Active);
    m.ClickActive();
    CHECK(m.Current() == Mode::Off);
    m.ClickActive();
    CHECK(m.Current() == Mode::Active);
    m.ClickFollowSchedule();
    CHECK(m.Current() == Mode::Scheduled);
    m.ClickFollowSchedule();
    CHECK(m.Current() == Mode::Off);
}

TEST(mode_clicking_running_timer_cancels) {
    ModeMachine m;
    m.Restore(Mode::Scheduled);
    m.ClickTimed(Mode::ActiveFor, 45, 0);
    m.ClickTimed(Mode::ActiveFor, 45, kMin);
    CHECK(m.Current() == Mode::Scheduled);
    // Active while a timer runs switches to persistent Active.
    m.ClickTimed(Mode::InactiveFor, 5, 0);
    m.ClickActive();
    CHECK(m.Current() == Mode::Active);
    CHECK(m.Persistent() == Mode::Active);
}

TEST(mode_restore_never_timed) {
    ModeMachine m;
    m.Restore(Mode::ActiveFor);
    CHECK(m.Current() == Mode::Active);
    m.Restore(Mode::Off);
    CHECK(m.Current() == Mode::Off);
}

TEST(mode_follow_schedule_toggle) {
    ModeMachine m;
    m.Restore(Mode::Active);
    CHECK(m.SetFollowSchedule(true));
    CHECK(m.Current() == Mode::Scheduled);
    CHECK(!m.SetFollowSchedule(true));
    CHECK(m.SetFollowSchedule(false));
    CHECK(m.Current() == Mode::Off);
    m.ClickActive();
    CHECK(!m.SetFollowSchedule(false));
    CHECK(m.Current() == Mode::Active);
}

TEST(mode_effective_state) {
    EffectiveInput in;
    in.mode = Mode::Active;
    Effective e = Evaluate(in);
    CHECK(e.keepAwake && e.led == Led::Green && e.pause == PauseReason::None);

    in.mode = Mode::ActiveFor;
    e = Evaluate(in);
    CHECK(e.keepAwake && e.led == Led::Amber);

    in.mode = Mode::Scheduled;
    in.scheduleActiveNow = true;
    CHECK(Evaluate(in).led == Led::Amber);
    in.scheduleActiveNow = false;
    e = Evaluate(in);
    CHECK(!e.keepAwake && e.led == Led::Red && e.pause == PauseReason::None);

    in.mode = Mode::InactiveFor;
    CHECK(!Evaluate(in).keepAwake);
    in.mode = Mode::Off;
    CHECK(!Evaluate(in).keepAwake);
}

TEST(mode_effective_conditions) {
    EffectiveInput in;
    in.mode = Mode::Active;
    in.locked = true;
    CHECK(Evaluate(in).keepAwake);  // locked, but pausing is off
    in.pauseWhenLocked = true;
    Effective e = Evaluate(in);
    CHECK(!e.keepAwake && e.led == Led::Red && e.pause == PauseReason::Locked);
    in.locked = false;
    in.onBattery = true;
    CHECK(Evaluate(in).keepAwake);  // on battery, but "only on AC" is off
    in.onlyOnAc = true;
    e = Evaluate(in);
    CHECK(!e.keepAwake && e.pause == PauseReason::Battery);
    in.onBattery = false;
    CHECK(Evaluate(in).keepAwake);
    in.mode = Mode::Off;
    in.onBattery = true;
    CHECK(Evaluate(in).pause == PauseReason::None);  // nothing to pause
}

TEST(mode_until_returns_to_previous) {
    constexpr uint64_t kHour = 36000000000ull;  // FILETIME ticks
    const uint64_t now = 133000000000000000ull;
    ModeMachine m;
    m.Restore(Mode::Scheduled);
    CHECK(!m.StartUntil(now, now));  // not in the future
    CHECK(m.Current() == Mode::Scheduled);
    CHECK(m.StartUntil(now + kHour, now));
    CHECK(m.Current() == Mode::ActiveUntil);
    CHECK(m.Persistent() == Mode::Scheduled);
    CHECK_EQ(m.UntilUtc(), now + kHour);
    CHECK_EQ(m.RemainingUntilMs(now), uint64_t{3600000});
    CHECK(ModeWantsAwake(Mode::ActiveUntil, false));
    CHECK(!m.UpdateUntil(now + kHour - 1));
    CHECK(!m.Update(0));  // the tick clock doesn't end it
    CHECK(m.UpdateUntil(now + kHour));
    CHECK(m.Current() == Mode::Scheduled);
    CHECK_EQ(m.UntilUtc(), uint64_t{0});
}

TEST(mode_until_chains_with_timers_and_cancels) {
    constexpr uint64_t kHour = 36000000000ull;
    const uint64_t now = 133000000000000000ull;
    ModeMachine m;
    m.Restore(Mode::Off);
    m.ClickTimed(Mode::ActiveFor, 30, 0);
    CHECK(m.StartUntil(now + kHour, now));  // replaces the timer, keeps the original previous mode
    CHECK(m.Current() == Mode::ActiveUntil && m.Persistent() == Mode::Off && m.TimedMinutes() == 0);
    CHECK(!m.Update(31 * kMin));  // the old timer's end no longer applies
    CHECK(m.ClickTimed(Mode::InactiveFor, 15, 0));
    CHECK(m.Current() == Mode::InactiveFor && m.UntilUtc() == 0 && m.Persistent() == Mode::Off);
    CHECK(m.StartUntil(now + kHour, now));
    CHECK(m.CancelTimed());
    CHECK(m.Current() == Mode::Off);
    CHECK(!m.CancelTimed());  // nothing running
    CHECK(m.StartUntil(now + kHour, now));
    CHECK(m.ClickActive());  // a persistent mode replaces it
    CHECK(m.Current() == Mode::Active && m.UntilUtc() == 0);
}

TEST(mode_until_restore) {
    constexpr uint64_t kHour = 36000000000ull;
    const uint64_t now = 133000000000000000ull;
    ModeMachine m;
    m.Restore(Mode::Scheduled, now + kHour, now);
    CHECK(m.Current() == Mode::ActiveUntil && m.Persistent() == Mode::Scheduled);
    m.Restore(Mode::Off, now - kHour, now);  // already passed
    CHECK(m.Current() == Mode::Off && m.UntilUtc() == 0);
    m.Restore(Mode::Active, 0, now);  // none saved
    CHECK(m.Current() == Mode::Active);
}
