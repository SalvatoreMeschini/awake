// System conditions.
// (C) 2026 Salvatore Meschini. MIT License.
#include "system/conditions.h"

#include "util/debug.h"

#include <wtsapi32.h>

namespace {

bool QueryLocked() {
    LPWSTR buffer = nullptr;
    DWORD bytes = 0;
    bool locked = false;
    if (::WTSQuerySessionInformationW(WTS_CURRENT_SERVER_HANDLE, WTS_CURRENT_SESSION, WTSSessionInfoEx, &buffer,
                                      &bytes) &&
        buffer) {
        if (bytes >= sizeof(WTSINFOEXW)) {
            const auto* info = reinterpret_cast<const WTSINFOEXW*>(buffer);
            if (info->Level == 1) locked = info->Data.WTSInfoExLevel1.SessionFlags == WTS_SESSIONSTATE_LOCK;
        }
        ::WTSFreeMemory(buffer);
    }
    return locked;
}

void QueryPower(bool& hasBattery, bool& onBattery) {
    SYSTEM_POWER_STATUS sps{};
    if (!::GetSystemPowerStatus(&sps)) {
        hasBattery = false;
        onBattery = false;
        return;
    }
    // 128 = no system battery, 255 = unknown. A PC without a battery always counts as plugged in.
    hasBattery = sps.BatteryFlag != 255 && !(sps.BatteryFlag & 128);
    onBattery = hasBattery && sps.ACLineStatus == 0;
}

}  // namespace

bool Conditions::Init(HWND hwnd) {
    hwnd_ = hwnd;
    sessionRegistered_ = ::WTSRegisterSessionNotification(hwnd, NOTIFY_FOR_THIS_SESSION) != FALSE;
    if (!sessionRegistered_) AWAKE_LOG(L"WTSRegisterSessionNotification failed (%lu)", ::GetLastError());
    acdc_.Reset(::RegisterPowerSettingNotification(hwnd, &GUID_ACDC_POWER_SOURCE, DEVICE_NOTIFY_WINDOW_HANDLE));
    locked_ = QueryLocked();
    QueryPower(hasBattery_, onBattery_);
    return true;
}

bool Conditions::RetrySessionRegistration() {
    if (sessionRegistered_) return true;
    sessionRegistered_ = ::WTSRegisterSessionNotification(hwnd_, NOTIFY_FOR_THIS_SESSION) != FALSE;
    if (sessionRegistered_) locked_ = QueryLocked();
    return sessionRegistered_;
}

void Conditions::Shutdown() {
    if (sessionRegistered_) {
        ::WTSUnRegisterSessionNotification(hwnd_);
        sessionRegistered_ = false;
    }
    acdc_.Reset();
}

bool Conditions::OnSessionChange(WPARAM code) {
    bool locked = locked_;
    if (code == WTS_SESSION_LOCK) locked = true;
    else if (code == WTS_SESSION_UNLOCK) locked = false;
    else if (code == WTS_SESSION_LOGON || code == WTS_CONSOLE_CONNECT || code == WTS_REMOTE_CONNECT)
        locked = QueryLocked();
    else return false;
    if (locked == locked_) return false;
    locked_ = locked;
    return true;
}

bool Conditions::OnPowerSettingChange(const POWERBROADCAST_SETTING* s) {
    if (!s || s->PowerSetting != GUID_ACDC_POWER_SOURCE || s->DataLength < sizeof(DWORD)) return false;
    DWORD source = 0;
    for (DWORD i = 0; i < sizeof(DWORD); ++i) source |= static_cast<DWORD>(s->Data[i]) << (8 * i);
    // 0 = AC, 1 = battery (DC), 2 = short-term source such as a UPS.
    bool has = hasBattery_, on = onBattery_;
    QueryPower(has, on);
    const bool battery = source != 0 && (has || source == 2);
    const bool changed = battery != onBattery_ || has != hasBattery_;
    onBattery_ = battery;
    hasBattery_ = has || source == 2;
    return changed;
}

bool Conditions::RefreshPower() {
    bool has = false, on = false;
    QueryPower(has, on);
    const bool changed = has != hasBattery_ || on != onBattery_;
    hasBattery_ = has;
    onBattery_ = on;
    return changed;
}
