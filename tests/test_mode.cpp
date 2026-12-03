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
