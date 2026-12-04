// Keep-awake engine.
// (C) 2026 Salvatore Meschini. MIT License.
#include "system/keep_awake.h"

#include "util/debug.h"
#include "util/wstr.h"

namespace {

constexpr DWORD kVerifyDelayMs = 250;
constexpr ULONG kTimerTolerance = 1000;

// LASTINPUTINFO::dwTime is a 32-bit tick count, so idle time is computed on the low 32 bits of the tick clock.
// Unsigned subtraction makes the 49.7-day wrap harmless.
DWORD Tick32() { return static_cast<DWORD>(::GetTickCount64()); }

DWORD LastInputTick() {
    LASTINPUTINFO lii{sizeof(lii), 0};
    if (!::GetLastInputInfo(&lii)) return Tick32();
    return lii.dwTime;
}

}  // namespace

void KeepAwake::Init(HWND owner) { hwnd_ = owner; }

void KeepAwake::Shutdown() {
    if (hwnd_) {
        ::KillTimer(hwnd_, kTimerCheck);
        ::KillTimer(hwnd_, kTimerVerify);
    }
    checkArmed_ = false;
    SetPowerRequest(false);
    request_.Reset();
    active_ = false;
}

void KeepAwake::Configure(Method method, KeySpec key, bool fullKeyPress, int idleSeconds) {
    method_ = method;
    if (!(key == key_)) zeroMoveWorks_ = true;
    key_ = key;
    fullKeyPress_ = fullKeyPress;
    if (idleSeconds < kIdleMin) idleSeconds = kIdleMin;
    if (idleSeconds > kIdleMax) idleSeconds = kIdleMax;
    idleMs_ = static_cast<DWORD>(idleSeconds) * 1000u;
    selfHeal_ = false;
    if (checkArmed_) {
        ::KillTimer(hwnd_, kTimerCheck);
        checkArmed_ = false;
    }
    Update();
}

void KeepAwake::SetReason(const wchar_t* reason) {
    CopyStr(reason_, std::size(reason_), reason ? reason : L"Awake");
    if (request_) {
        const bool wasOn = requestOn_;
        SetPowerRequest(false);
        request_.Reset();
        if (wasOn) SetPowerRequest(true);
    }
}

void KeepAwake::Apply(bool keepAwake, bool locked) {
    if (active_ == keepAwake && locked_ == locked) return;
    active_ = keepAwake;
    locked_ = locked;
    if (!active_) selfHeal_ = false;
    Update();
}

void KeepAwake::Update() {
    const bool on = active_ && !waitingForUser_;
    const bool inputWanted = on && UsesInput(method_) && !locked_;
    // A power request is held for the methods other than Input, while the session is locked (input cannot reach
    // the desktop), and while input injection is failing.
    const bool powerWanted = on && (method_ != Method::Input || locked_ || selfHeal_);
    SetPowerRequest(powerWanted);

    if (inputWanted) {
        if (!checkArmed_) Check();
    } else {
        if (hwnd_) {
            ::KillTimer(hwnd_, kTimerCheck);
            ::KillTimer(hwnd_, kTimerVerify);
        }
        checkArmed_ = false;
        if (!active_ || !UsesInput(method_)) selfHeal_ = false;
    }
}

void KeepAwake::ArmCheck(DWORD delayMs) {
    if (delayMs < USER_TIMER_MINIMUM) delayMs = USER_TIMER_MINIMUM;
    checkArmed_ = ::SetCoalescableTimer(hwnd_, kTimerCheck, delayMs, nullptr, kTimerTolerance) != 0;
}

void KeepAwake::Check() {
    // GetTickCount and GETLASTINPUTINFO::dwTime share the same 32-bit clock; unsigned subtraction handles wrap.
    const DWORD idle = Tick32() - LastInputTick();
    if (idle >= idleMs_) {
        if (Inject()) {
            ArmCheck(idleMs_);
            return;
        }
        // SendInput itself failed: hold a power request and try again after the next interval.
        selfHeal_ = true;
        SetPowerRequest(active_);
        ArmCheck(idleMs_);
        return;
    }
    // The user is active: never inject, just look again when the idle threshold could be reached.
    ArmCheck(idleMs_ - idle);
}

bool KeepAwake::Inject() {
    INPUT in[2]{};
    UINT count = 0;
    if (key_.mouse) {
        in[0].type = INPUT_MOUSE;
        in[0].mi.dwFlags = MOUSEEVENTF_MOVE;
        in[0].mi.dwExtraInfo = kSignature;
        if (zeroMoveWorks_) {
            count = 1;
        } else {
            // Fallback: one pixel and back in the same batch, so the pointer does not move.
            in[0].mi.dx = 1;
            in[1] = in[0];
            in[1].mi.dx = -1;
            count = 2;
        }
    } else {
        const WORD vk = key_.vk;
        const WORD scan = static_cast<WORD>(::MapVirtualKeyW(vk, MAPVK_VK_TO_VSC));
        if (fullKeyPress_) {
            in[0].type = INPUT_KEYBOARD;
            in[0].ki.wVk = vk;
            in[0].ki.wScan = scan;
            in[0].ki.dwExtraInfo = kSignature;
            in[1] = in[0];
            in[1].ki.dwFlags = KEYEVENTF_KEYUP;
            count = 2;
        } else {
            // Key-up only: resets the idle timer without most programs seeing a key press.
            in[0].type = INPUT_KEYBOARD;
            in[0].ki.wVk = vk;
            in[0].ki.wScan = scan;
            in[0].ki.dwFlags = KEYEVENTF_KEYUP;
            in[0].ki.dwExtraInfo = kSignature;
            count = 1;
        }
    }
    injectTick_ = Tick32();
    if (::SendInput(count, in, sizeof(INPUT)) != count) {
        AWAKE_LOG(L"SendInput failed (error %lu)", ::GetLastError());
        return false;
    }
    ::SetTimer(hwnd_, kTimerVerify, kVerifyDelayMs, nullptr);
    return true;
}

void KeepAwake::Verify() {
    ::KillTimer(hwnd_, kTimerVerify);
    const bool updated = static_cast<int32_t>(LastInputTick() - injectTick_) >= 0;
    if (updated) {
        if (selfHeal_) {
            selfHeal_ = false;
            Update();
        }
        return;
    }
    if (key_.mouse && zeroMoveWorks_) {
        // Some builds ignore a zero-distance move: switch to the +1/-1 pixel fallback.
        zeroMoveWorks_ = false;
        AWAKE_LOG(L"zero-distance mouse move did not reset the idle timer; using the 1 px fallback");
    }
    if (!loggedBlocked_) {
        // Typically UIPI: an elevated window is in the foreground and blocks our input.
        AWAKE_LOG(L"injected input did not update GetLastInputInfo; holding a power request instead");
        loggedBlocked_ = true;
    }
    if (!selfHeal_) {
        selfHeal_ = true;
        Update();
    }
}

bool KeepAwake::OnTimer(UINT_PTR id) {
    if (id == kTimerCheck) {
        checkArmed_ = false;
        ::KillTimer(hwnd_, kTimerCheck);
        if (active_ && !waitingForUser_ && UsesInput(method_) && !locked_) Check();
        return true;
    }
    if (id == kTimerVerify) {
        Verify();
        return true;
    }
    return false;
}

void KeepAwake::OnResume(bool userPresent) {
    if (checkArmed_) {
        ::KillTimer(hwnd_, kTimerCheck);
        checkArmed_ = false;
    }
    waitingForUser_ = !userPresent;
    Update();
}

void KeepAwake::UserPresent() {
    if (!waitingForUser_) return;
    waitingForUser_ = false;
    Update();
}

void KeepAwake::SetPowerRequest(bool on) {
    // SystemOnly leaves the screen out: it turns off after the Windows timeout while the PC stays awake.
    const bool display = on && method_ != Method::SystemOnly;
    if (on == systemOn_ && display == displayOn_) return;
    if (on && !request_) {
        REASON_CONTEXT ctx{};
        ctx.Version = POWER_REQUEST_CONTEXT_VERSION;
        ctx.Flags = POWER_REQUEST_CONTEXT_SIMPLE_STRING;
        ctx.Reason.SimpleReasonString = reason_;
        request_.Reset(::PowerCreateRequest(&ctx));
        if (!request_) {
            AWAKE_LOG(L"PowerCreateRequest failed (error %lu)", ::GetLastError());
            return;
        }
    }
    // Requests are counted, so each type is set at most once and cleared only if it was set.
    systemOn_ = SwitchRequest(PowerRequestSystemRequired, systemOn_, on);
    displayOn_ = SwitchRequest(PowerRequestDisplayRequired, displayOn_, display);
    requestOn_ = systemOn_ || displayOn_;
}

bool KeepAwake::SwitchRequest(POWER_REQUEST_TYPE type, bool isOn, bool on) {
    if (isOn == on || !request_) return isOn && request_;
    if (!on) {
        ::PowerClearRequest(request_.Get(), type);
        return false;
    }
    if (::PowerSetRequest(request_.Get(), type)) return true;
    AWAKE_LOG(L"PowerSetRequest(%d) failed (error %lu)", static_cast<int>(type), ::GetLastError());
    return false;
}
