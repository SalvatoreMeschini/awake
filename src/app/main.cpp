// Awake: keeps your PC awake. Entry point: single instance and message loop.
// (C) 2026 Salvatore Meschini. MIT License.
#include "app/app.h"
#include "util/handles.h"

#if defined(_MSC_VER) && defined(_DEBUG) && !defined(AWAKE_ASAN)
#include <crtdbg.h>
#endif

namespace {

// The hidden window of the copy that is already running for this user. Another user's copy in the same session (Run
// as different user) is left alone; a copy of an older version, which does not tag its window, is still accepted.
HWND FindRunningCopy() {
    const uintptr_t mine = UserTag();
    HWND untagged = nullptr, any = nullptr;
    for (HWND h = ::FindWindowExW(nullptr, nullptr, kHiddenClass, nullptr); h;
         h = ::FindWindowExW(nullptr, h, kHiddenClass, nullptr)) {
        const auto tag = reinterpret_cast<uintptr_t>(::GetPropW(h, kUserProp));
        if (mine != 0 && tag == mine) return h;
        if (tag == 0 && !untagged) untagged = h;
        if (!any) any = h;
    }
    return mine != 0 ? untagged : any;  // without our own tag, behave as before: the first copy found
}

}  // namespace

int WINAPI wWinMain(_In_ HINSTANCE inst, _In_opt_ HINSTANCE, _In_ PWSTR cmdLine, _In_ int) {
#if defined(_MSC_VER) && defined(_DEBUG) && !defined(AWAKE_ASAN)
    _CrtSetDbgFlag(_CRTDBG_ALLOC_MEM_DF | _CRTDBG_LEAK_CHECK_DF);
    // Leak reports go to the debugger and, when redirected, to stderr.
    _CrtSetReportMode(_CRT_WARN, _CRTDBG_MODE_DEBUG | _CRTDBG_MODE_FILE);
    _CrtSetReportFile(_CRT_WARN, _CRTDBG_FILE_STDERR);
#endif
    ::HeapSetInformation(nullptr, HeapEnableTerminationOnCorruption, nullptr, 0);
    ::SetSearchPathMode(BASE_SEARCH_PATH_ENABLE_SAFE_SEARCHMODE | BASE_SEARCH_PATH_PERMANENT);
    ::SetDefaultDllDirectories(LOAD_LIBRARY_SEARCH_SYSTEM32);

    // One instance per user session. A second launch asks the first one to open Settings and exits.
    // (Debug builds: the self-test runs next to a normal copy, so it skips this.)
#if defined(_DEBUG) || defined(AWAKE_SELFTEST)
    // AWAKE_TEST_INSTANCE=1 does the same for interactive testing next to a copy that is in use.
    wchar_t testInstance[4] = L"";
    const bool selfTest =
        (cmdLine && ::wcsstr(cmdLine, L"--selftest") != nullptr) ||
        (::GetEnvironmentVariableW(L"AWAKE_TEST_INSTANCE", testInstance, 4) && testInstance[0] == L'1');
#else
    const bool selfTest = false;
#endif
    UniqueKernelHandle mutex(selfTest ? nullptr : ::CreateMutexW(nullptr, TRUE, kMutexName));
    if (!selfTest && (!mutex || ::GetLastError() == ERROR_ALREADY_EXISTS)) {
        // A second copy started by the sign-in entry (while a copy started by hand is already running) just exits;
        // any other second launch asks the running copy to open Settings.
        HWND other = FindRunningCopy();
        const bool autostartLaunch = cmdLine && ::wcsstr(cmdLine, L"--autostart") != nullptr;
        if (other && !autostartLaunch) {
            ::AllowSetForegroundWindow(ASFW_ANY);
            ::PostMessageW(other, ::RegisterWindowMessageW(kShowSettingsMessage), 0, 0);
        }
        return 0;
    }

    const int rc = App::Get().Run(inst, cmdLine);
    if (mutex) ::ReleaseMutex(mutex.Get());
    return rc;
}
