// Keep-awake engine: idle-aware input simulation and power requests, with self-healing.
// (C) 2026 Salvatore Meschini. MIT License.
#pragma once

#include "util/win.h"
#include "core/settings.h"
#include "util/handles.h"

class KeepAwake {
public:
    static constexpr UINT_PTR kTimerCheck = 101;
    static constexpr UINT_PTR kTimerVerify = 102;
    static constexpr ULONG_PTR kSignature = 0x4157414Bu;  // 'AWAK': marks our own injected input

    void Init(HWND owner);
    void Shutdown();

    void Configure(Method method, KeySpec key, bool fullKeyPress, int idleSeconds);
    // Localised reason shown by "powercfg /requests". Re-creates the request if needed.
    void SetReason(const wchar_t* reason);
    // keepAwake: the effective state. locked: the session is locked (input cannot reach the desktop).
    void Apply(bool keepAwake, bool locked);
    // Returns true when the timer belonged to the engine.
    bool OnTimer(UINT_PTR id);
    // The PC resumed. userPresent = false for an automatic (unattended) wake, e.g. a maintenance or update timer:
    // the engine then stays idle, so that the PC can go back to sleep, until UserPresent() is called.
    void OnResume(bool userPresent);
    void UserPresent();

    bool PowerRequestHeld() const { return requestOn_; }

private:
    void Update();
    void Check();
    void Verify();
    bool Inject();
    void SetPowerRequest(bool on);
    // Sets or clears one request type; returns whether it is now set.
    bool SwitchRequest(POWER_REQUEST_TYPE type, bool isOn, bool on);
    void ArmCheck(DWORD delayMs);

    HWND hwnd_ = nullptr;
    Method method_ = Method::Input;
    KeySpec key_;
    bool fullKeyPress_ = false;
    DWORD idleMs_ = 50000;

    bool active_ = false;
    bool locked_ = false;
    bool selfHeal_ = false;        // input injection is failing: hold a power request instead
    bool waitingForUser_ = false;  // woken without a user (PBT_APMRESUMEAUTOMATIC only)
    bool checkArmed_ = false;
    bool zeroMoveWorks_ = true;
    bool loggedBlocked_ = false;

    UniqueKernelHandle request_;
    bool requestOn_ = false;  // either type is set
    bool systemOn_ = false;
    bool displayOn_ = false;
    wchar_t reason_[128] = L"Awake";
    DWORD injectTick_ = 0;
};
