// Mode state machine and effective-state evaluation. Pure logic, unit-tested.
// (C) 2026 Salvatore Meschini. MIT License.
#pragma once

#include <cstdint>

// ActiveFor/InactiveFor last a number of minutes (tick count); ActiveUntil ends at a date and time (UTC FILETIME).
enum class Mode : uint8_t { Off, Active, Scheduled, ActiveFor, InactiveFor, ActiveUntil };

enum class Led : uint8_t { Green, Amber, Red };

enum class PauseReason : uint8_t { None, Locked, Battery };

// Timed modes end by themselves and then go back to the mode that was running before them.
constexpr bool IsTimed(Mode m) { return m == Mode::ActiveFor || m == Mode::InactiveFor || m == Mode::ActiveUntil; }
constexpr bool IsPersistent(Mode m) { return !IsTimed(m); }

class ModeMachine {
public:
    Mode Current() const { return mode_; }
    // The mode that is saved to disk: the current mode, or the mode a timer returns to.
    Mode Persistent() const { return IsTimed(mode_) ? previous_ : mode_; }
    uint32_t TimedMinutes() const { return IsTimed(mode_) ? minutes_ : 0; }
    uint64_t EndTick() const { return endTick_; }
    uint64_t RemainingMs(uint64_t now) const { return endTick_ > now ? endTick_ - now : 0; }  // ActiveFor/InactiveFor
    // ActiveUntil: the target (UTC FILETIME), 0 in the other modes.
    uint64_t UntilUtc() const { return mode_ == Mode::ActiveUntil ? untilUtc_ : 0; }
    uint64_t RemainingUntilMs(uint64_t nowUtc) const { return UntilUtc() > nowUtc ? (untilUtc_ - nowUtc) / 10000 : 0; }

    // Startup: restore the saved persistent mode. ActiveFor/InactiveFor are never restored; ActiveUntil is
    // resumed (on top of 'persistent') while 'untilUtc' is still ahead of 'nowUtc'.
    void Restore(Mode persistent);
    void Restore(Mode persistent, uint64_t untilUtc, uint64_t nowUtc);

    // Menu actions. Each returns true when the state changed.
    bool ClickActive();
    bool ClickFollowSchedule();
    bool ClickTimed(Mode timed, uint32_t minutes, uint64_t now);
    // Keeps the PC awake until 'untilUtc', replacing any running timed mode. Fails when it isn't after 'nowUtc'.
    bool StartUntil(uint64_t untilUtc, uint64_t nowUtc);
    // Ends the running timed mode early (its ticked item in the menu): back to the previous mode.
    bool CancelTimed();
    // Schedule window: "Follow this schedule" saved on or off.
    bool SetFollowSchedule(bool follow);

    // Ends an expired timed mode. Call on the timer, on resume and whenever the state is evaluated.
    bool Update(uint64_t now);
    // Ends ActiveUntil once its target has passed (wall clock, so also after sleep or a clock change).
    bool UpdateUntil(uint64_t nowUtc);

private:
    void SetPersistent(Mode m);
    Mode mode_ = Mode::Active;
    Mode previous_ = Mode::Off;
    uint64_t endTick_ = 0;
    uint64_t untilUtc_ = 0;
    uint32_t minutes_ = 0;
};

struct EffectiveInput {
    Mode mode = Mode::Off;
    bool scheduleActiveNow = false;
    bool pauseWhenLocked = false;
    bool locked = false;
    bool onlyOnAc = false;
    bool onBattery = false;
};

struct Effective {
    bool keepAwake = false;
    Led led = Led::Red;
    PauseReason pause = PauseReason::None;
};

bool ModeWantsAwake(Mode mode, bool scheduleActiveNow);
Effective Evaluate(const EffectiveInput& in);
