// Mode state machine.
// (C) 2026 Salvatore Meschini. MIT License.
#include "core/mode.h"

void ModeMachine::SetPersistent(Mode m) {
    mode_ = m;
    previous_ = Mode::Off;
    endTick_ = 0;
    untilUtc_ = 0;
    minutes_ = 0;
}

void ModeMachine::Restore(Mode persistent) { SetPersistent(IsPersistent(persistent) ? persistent : Mode::Active); }

void ModeMachine::Restore(Mode persistent, uint64_t untilUtc, uint64_t nowUtc) {
    Restore(persistent);
    StartUntil(untilUtc, nowUtc);
}

bool ModeMachine::ClickActive() {
    SetPersistent(mode_ == Mode::Active ? Mode::Off : Mode::Active);
    return true;
}

bool ModeMachine::ClickFollowSchedule() {
    SetPersistent(mode_ == Mode::Scheduled ? Mode::Off : Mode::Scheduled);
    return true;
}

bool ModeMachine::ClickTimed(Mode timed, uint32_t minutes, uint64_t now) {
    if (!IsTimed(timed) || minutes == 0) return false;
    if (mode_ == timed && minutes_ == minutes) {
        // Clicking the running timed item cancels it.
        SetPersistent(previous_);
        return true;
    }
    if (!IsTimed(mode_)) previous_ = mode_;  // chaining timed modes keeps the original previous mode
    mode_ = timed;
    minutes_ = minutes;
    endTick_ = now + uint64_t{minutes} * 60000u;
    untilUtc_ = 0;
    return true;
}

bool ModeMachine::StartUntil(uint64_t untilUtc, uint64_t nowUtc) {
    if (untilUtc <= nowUtc) return false;
    if (!IsTimed(mode_)) previous_ = mode_;
    mode_ = Mode::ActiveUntil;
    untilUtc_ = untilUtc;
    endTick_ = 0;
    minutes_ = 0;
    return true;
}

bool ModeMachine::CancelTimed() {
    if (!IsTimed(mode_)) return false;
    SetPersistent(previous_);
    return true;
}

bool ModeMachine::SetFollowSchedule(bool follow) {
    if (follow) {
        if (mode_ == Mode::Scheduled) return false;
        SetPersistent(Mode::Scheduled);
        return true;
    }
    if (mode_ == Mode::Scheduled) {
        SetPersistent(Mode::Off);
        return true;
    }
    return false;
}

bool ModeMachine::Update(uint64_t now) {
    if ((mode_ == Mode::ActiveFor || mode_ == Mode::InactiveFor) && now >= endTick_) {
        SetPersistent(previous_);
        return true;
    }
    return false;
}

bool ModeMachine::UpdateUntil(uint64_t nowUtc) {
    if (mode_ == Mode::ActiveUntil && nowUtc >= untilUtc_) {
        SetPersistent(previous_);
        return true;
    }
    return false;
}

bool ModeWantsAwake(Mode mode, bool scheduleActiveNow) {
    switch (mode) {
    case Mode::Active:
    case Mode::ActiveFor:
    case Mode::ActiveUntil: return true;
    case Mode::Scheduled: return scheduleActiveNow;
    case Mode::Off:
    case Mode::InactiveFor: return false;
    }
    return false;
}

Effective Evaluate(const EffectiveInput& in) {
    Effective out;
    const bool wants = ModeWantsAwake(in.mode, in.scheduleActiveNow);
    const bool pausedLocked = in.pauseWhenLocked && in.locked;
    const bool pausedBattery = in.onlyOnAc && in.onBattery;
    out.keepAwake = wants && !pausedLocked && !pausedBattery;
    if (wants && pausedLocked) out.pause = PauseReason::Locked;
    else if (wants && pausedBattery) out.pause = PauseReason::Battery;
    if (!out.keepAwake) out.led = Led::Red;
    else if (in.mode == Mode::Active) out.led = Led::Green;
    else out.led = Led::Amber;
    return out;
}
