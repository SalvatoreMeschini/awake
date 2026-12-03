// Integration test: an injected zero-distance mouse move must update GetLastInputInfo.
// Skipped (reported as passing with a note) when there is no interactive desktop, e.g. on a locked session.
// (C) 2026 Salvatore Meschini. MIT License.
#include "test.h"

#include "util/win.h"

namespace {

DWORD LastInput() {
    LASTINPUTINFO lii{sizeof(lii), 0};
    ::GetLastInputInfo(&lii);
    return lii.dwTime;
}

bool WaitForUpdate(DWORD before) {
    for (int i = 0; i < 40; ++i) {
        if (LastInput() != before) return true;
        ::Sleep(25);
    }
    return false;
}

bool InteractiveDesktop() {
    HDESK desk = ::OpenInputDesktop(0, FALSE, GENERIC_READ);
    if (!desk) return false;
    ::CloseDesktop(desk);
    return true;
}

}  // namespace

TEST(input_mouse_nudge_updates_last_input) {
    if (!InteractiveDesktop()) {
        std::printf("    (skipped: no interactive input desktop)\n");
        return;
    }
    // Let a tick pass so a change is observable.
    ::Sleep(40);
    DWORD before = LastInput();
    INPUT in{};
    in.type = INPUT_MOUSE;
    in.mi.dwFlags = MOUSEEVENTF_MOVE;
    in.mi.dx = 0;
    in.mi.dy = 0;
    if (::SendInput(1, &in, sizeof(INPUT)) != 1) {
        std::printf("    (skipped: SendInput was blocked)\n");
        return;
    }
    bool updated = WaitForUpdate(before);
    if (!updated) std::printf("    note: a zero-distance move did not update GetLastInputInfo on this build\n");
    CHECK(updated);
}

TEST(input_key_up_only_updates_last_input) {
    if (!InteractiveDesktop()) return;
    ::Sleep(40);
    DWORD before = LastInput();
    INPUT in{};
    in.type = INPUT_KEYBOARD;
    in.ki.wVk = VK_F15;
    in.ki.wScan = static_cast<WORD>(::MapVirtualKeyW(VK_F15, MAPVK_VK_TO_VSC));
    in.ki.dwFlags = KEYEVENTF_KEYUP;
    if (::SendInput(1, &in, sizeof(INPUT)) != 1) return;
    CHECK(WaitForUpdate(before));
}
