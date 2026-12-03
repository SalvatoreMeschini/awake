// System conditions: session lock state and AC/battery power source, with notifications.
// (C) 2026 Salvatore Meschini. MIT License.
#pragma once

#include "util/win.h"
#include "util/handles.h"

class Conditions {
public:
    bool Init(HWND hwnd);
    // WTSRegisterSessionNotification fails early at sign-in until Remote Desktop Services is ready. Returns true
    // once registered (call again from a timer until it does).
    bool RetrySessionRegistration();
    bool SessionRegistered() const { return sessionRegistered_; }
    void Shutdown();

    bool Locked() const { return locked_; }
    bool OnBattery() const { return onBattery_; }
    bool HasBattery() const { return hasBattery_; }

    // Message handlers; each returns true when the state changed.
    bool OnSessionChange(WPARAM code);
    bool OnPowerSettingChange(const POWERBROADCAST_SETTING* setting);
    // Re-reads the power source (e.g. after resume).
    bool RefreshPower();

private:
    HWND hwnd_ = nullptr;
    bool sessionRegistered_ = false;
    UniquePowerNotify acdc_;
    bool locked_ = false;
    bool onBattery_ = false;
    bool hasBattery_ = false;
};
