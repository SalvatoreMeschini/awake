// Compile-time build information: date, toolchain and target architecture.
// (C) 2026 Salvatore Meschini. MIT License.
#pragma once

#include "wstr.h"

#define AWAKE_WIDEN2(x) L##x
#define AWAKE_WIDEN(x) AWAKE_WIDEN2(x)
#define AWAKE_STR2(x) #x
#define AWAKE_STR(x) AWAKE_STR2(x)

namespace buildinfo {

// __DATE__ ("Dec  3 2026") and __TIME__ ("11:22:33") as ISO "2026-12-03 11:22".
inline void Date(WBuf<32>& out) {
    const char* d = __DATE__;
    const char* t = __TIME__;
    static const char kMonths[] = "JanFebMarAprMayJunJulAugSepOctNovDec";
    int month = 1;
    for (int i = 0; i < 12; ++i) {
        if (d[0] == kMonths[i * 3] && d[1] == kMonths[i * 3 + 1] && d[2] == kMonths[i * 3 + 2]) month = i + 1;
    }
    const int day = (d[4] == ' ' ? 0 : d[4] - '0') * 10 + (d[5] - '0');
    out.Clear();
    for (int i = 7; i < 11; ++i) out.Append(static_cast<wchar_t>(d[i]));
    out.Append(L'-').AppendUInt(static_cast<uint64_t>(month), 2).Append(L'-').AppendUInt(static_cast<uint64_t>(day), 2);
    out.Append(L' ');
    for (int i = 0; i < 5; ++i) out.Append(static_cast<wchar_t>(t[i]));
}

inline void Toolchain(WBuf<64>& out) {
    out.Clear();
#if defined(__INTEL_LLVM_COMPILER)
    out.Append(L"Intel oneAPI icx ").AppendUInt(__INTEL_LLVM_COMPILER);
#elif defined(__MINGW32__) && defined(__GNUC__)
    out.Append(L"MinGW-w64 GCC ")
        .AppendUInt(__GNUC__)
        .Append(L'.')
        .AppendUInt(__GNUC_MINOR__)
        .Append(L'.')
        .AppendUInt(__GNUC_PATCHLEVEL__);
#elif defined(_MSC_FULL_VER)
    // 194435207 -> 19.44.35207
    out.Append(L"MSVC ").AppendUInt(_MSC_FULL_VER / 10000000).Append(L'.');
    out.AppendUInt((_MSC_FULL_VER / 100000) % 100, 2).Append(L'.').AppendUInt(_MSC_FULL_VER % 100000, 5);
#else
    out.Append(L"unknown compiler");
#endif
}

inline const wchar_t* Arch() {
#if defined(_M_ARM64) || defined(__aarch64__)
    return L"ARM64";
#elif defined(_M_X64) || defined(__x86_64__)
    return L"x64";
#else
    return L"unknown";
#endif
}

}  // namespace buildinfo
