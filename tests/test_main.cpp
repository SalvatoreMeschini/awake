// Test runner entry point.
// (C) 2026 Salvatore Meschini. MIT License.
#include "test.h"

#include "util/win.h"
#include <cwchar>

namespace test {

namespace {
int g_failures = 0;
bool g_currentFailed = false;
}  // namespace

Case*& Head() {
    static Case* head = nullptr;
    return head;
}

void Register(Case* c) {
    // Append so tests run in registration (file) order.
    Case** p = &Head();
    while (*p) p = &(*p)->next;
    *p = c;
}

void Fail(const char* file, int line, const char* expr) {
    std::printf("    %s(%d): CHECK failed: %s\n", file, line, expr);
    ++g_failures;
    g_currentFailed = true;
}

}  // namespace test

int wmain(int argc, wchar_t** argv) {
    const wchar_t* filter = argc > 1 ? argv[1] : nullptr;
    int run = 0, failedCases = 0;
    for (test::Case* c = test::Head(); c; c = c->next) {
        if (filter) {
            wchar_t wname[128];
            ::MultiByteToWideChar(CP_UTF8, 0, c->name, -1, wname, 128);
            if (!::wcsstr(wname, filter)) continue;
        }
        test::g_currentFailed = false;
        c->fn();
        ++run;
        if (test::g_currentFailed) {
            ++failedCases;
            std::printf("  FAIL  %s\n", c->name);
        } else {
            std::printf("  pass  %s\n", c->name);
        }
    }
    std::printf("%d test(s), %d failed, %d failed check(s)\n", run, failedCases, test::g_failures);
    return failedCases == 0 ? 0 : 1;
}
