// Mode state machine and effective-state evaluation. Pure logic, unit-tested.
// (C) 2026 Salvatore Meschini. MIT License.
#pragma once

#include <cstdint>

enum class Mode : uint8_t { Off, Active, Scheduled, ActiveFor, InactiveFor };

enum class Led : uint8_t { Green, Amber, Red };

enum class PauseReason : uint8_t { None, Locked, Battery };

constexpr bool IsTimed(Mode m) { return m == Mode::ActiveFor || m == Mode::InactiveFor; }
constexpr bool IsPersistent(Mode m) { return !IsTimed(m); }

class ModeMachine {
public:
    Mode Current() const { return mode_; }
    // The mode that is saved to disk: the current mode, or the mode a timer returns to.
    Mode Persistent() const { return IsTimed(mode_) ? previous_ : mode_; }
    uint32_t TimedMinutes() const { return IsTimed(mode_) ? minutes_ : 0; }
    uint64_t EndTick() const { return endTick_; }
    uint64_t RemainingMs(uint64_t now) const { return IsTimed(mode_) && endTick_ > now ? endTick_ - now : 0; }

    // Startup: restore the saved persistent mode (timed modes are never restored).
    void Restore(Mode persistent);

    // Menu actions. Each returns true when the state changed.
    bool ClickActive();
    bool ClickFollowSchedule();
    bool ClickTimed(Mode timed, uint32_t minutes, uint64_t now);
    // Schedule window: "Follow this schedule" saved on or off.
    bool SetFollowSchedule(bool follow);

    // Ends an expired timed mode. Call on the timer, on resume and whenever the state is evaluated.
    bool Update(uint64_t now);

private:
    void SetPersistent(Mode m);
    Mode mode_ = Mode::Active;
    Mode previous_ = Mode::Off;
    uint64_t endTick_ = 0;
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
