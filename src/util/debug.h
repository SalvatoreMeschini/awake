// Debug-only logging through OutputDebugStringW. Compiles to nothing in release builds.
// (C) 2026 Salvatore Meschini. MIT License.
#pragma once

#include "win.h"

#if defined(_DEBUG) || defined(AWAKE_DEBUG_LOG)
#include <cstdarg>
#include <cwchar>
inline void DebugLog(const wchar_t* fmt, ...) {
    wchar_t buf[1100];  // wvsprintfW writes at most 1024 characters
    int n = ::wsprintfW(buf, L"[Awake] ");
    va_list ap;
    va_start(ap, fmt);
    ::wvsprintfW(buf + n, fmt, ap);
    va_end(ap);
    ::lstrcatW(buf, L"\n");
    ::OutputDebugStringW(buf);
}
#define AWAKE_LOG(...) DebugLog(__VA_ARGS__)
#else
#define AWAKE_LOG(...) ((void)0)
#endif
