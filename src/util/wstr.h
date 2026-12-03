// Fixed-capacity wide-string buffer and small string helpers.
// (C) 2026 Salvatore Meschini. MIT License.
#pragma once

#include "win.h"
#include <cstddef>
#include <cstdint>
#include <cwchar>
#include <string_view>

// Copies src into dst (capacity in characters, including the terminator). Always terminates.
inline size_t CopyStr(wchar_t* dst, size_t cap, std::wstring_view src) noexcept {
    if (cap == 0) return 0;
    size_t n = src.size() < cap - 1 ? src.size() : cap - 1;
    for (size_t i = 0; i < n; ++i) dst[i] = src[i];
    dst[n] = L'\0';
    return n;
}

inline bool IsSpace(wchar_t c) noexcept {
    return c == L' ' || c == L'\t' || c == L'\r' || c == L'\n' || c == L'\f' || c == L'\v' || c == 0xFEFF ||
           c == 0x00A0;
}

inline std::wstring_view Trim(std::wstring_view s) noexcept {
    while (!s.empty() && IsSpace(s.front())) s.remove_prefix(1);
    while (!s.empty() && IsSpace(s.back())) s.remove_suffix(1);
    return s;
}

// Ordinal, case-insensitive comparison (ASCII and Unicode simple case folding via the OS).
inline bool EqualsI(std::wstring_view a, std::wstring_view b) noexcept {
    if (a.size() != b.size()) return false;
    if (a.empty()) return true;
    return ::CompareStringOrdinal(a.data(), static_cast<int>(a.size()), b.data(), static_cast<int>(b.size()), TRUE) ==
           CSTR_EQUAL;
}

inline bool StartsWithI(std::wstring_view s, std::wstring_view prefix) noexcept {
    return s.size() >= prefix.size() && EqualsI(s.substr(0, prefix.size()), prefix);
}

// Parses a non-negative decimal integer. Returns false on any non-digit or overflow past 'maxValue'.
inline bool ParseUInt(std::wstring_view s, uint32_t maxValue, uint32_t& out) noexcept {
    if (s.empty() || s.size() > 10) return false;
    uint64_t v = 0;
    for (wchar_t c : s) {
        if (c < L'0' || c > L'9') return false;
        v = v * 10 + static_cast<uint64_t>(c - L'0');
        if (v > maxValue) return false;
    }
    out = static_cast<uint32_t>(v);
    return true;
}

// Parses a signed decimal integer in [minValue, maxValue].
inline bool ParseInt(std::wstring_view s, int32_t minValue, int32_t maxValue, int32_t& out) noexcept {
    bool neg = false;
    if (!s.empty() && (s.front() == L'-' || s.front() == L'+')) {
        neg = s.front() == L'-';
        s.remove_prefix(1);
    }
    uint32_t u = 0;
    if (!ParseUInt(s, 0x80000000u, u)) return false;
    int64_t v = neg ? -static_cast<int64_t>(u) : static_cast<int64_t>(u);
    if (v < minValue || v > maxValue) return false;
    out = static_cast<int32_t>(v);
    return true;
}

// Parses "0xNN" or "NN" hexadecimal.
inline bool ParseHex(std::wstring_view s, uint32_t maxValue, uint32_t& out) noexcept {
    if (s.size() >= 2 && s[0] == L'0' && (s[1] == L'x' || s[1] == L'X')) s.remove_prefix(2);
    if (s.empty() || s.size() > 8) return false;
    uint64_t v = 0;
    for (wchar_t c : s) {
        uint32_t d;
        if (c >= L'0' && c <= L'9') d = static_cast<uint32_t>(c - L'0');
        else if (c >= L'a' && c <= L'f') d = static_cast<uint32_t>(c - L'a' + 10);
        else if (c >= L'A' && c <= L'F') d = static_cast<uint32_t>(c - L'A' + 10);
        else return false;
        v = v * 16 + d;
        if (v > maxValue) return false;
    }
    out = static_cast<uint32_t>(v);
    return true;
}

// A fixed-capacity, always-terminated wide string. Appends that do not fit are truncated.
template <size_t N>
class WBuf {
    static_assert(N >= 2, "WBuf needs room for at least one character");

public:
    WBuf() noexcept { d_[0] = L'\0'; }
    explicit WBuf(std::wstring_view s) noexcept { Assign(s); }

    const wchar_t* c_str() const noexcept { return d_; }
    wchar_t* data() noexcept { return d_; }
    size_t size() const noexcept { return len_; }
    bool empty() const noexcept { return len_ == 0; }
    static constexpr size_t capacity() noexcept { return N; }
    std::wstring_view view() const noexcept { return {d_, len_}; }
    operator std::wstring_view() const noexcept { return view(); }

    void Clear() noexcept {
        len_ = 0;
        d_[0] = L'\0';
    }
    WBuf& Assign(std::wstring_view s) noexcept {
        len_ = CopyStr(d_, N, s);
        return *this;
    }
    WBuf& Append(std::wstring_view s) noexcept {
        len_ += CopyStr(d_ + len_, N - len_, s);
        return *this;
    }
    WBuf& Append(wchar_t c) noexcept {
        if (len_ + 1 < N) {
            d_[len_++] = c;
            d_[len_] = L'\0';
        }
        return *this;
    }
    WBuf& AppendUInt(uint64_t v, size_t minDigits = 1) noexcept {
        constexpr size_t kMax = 24;
        wchar_t tmp[kMax];
        size_t pos = kMax;  // digits are written backwards from the end
        do {
            tmp[--pos] = static_cast<wchar_t>(L'0' + v % 10);
            v /= 10;
        } while (v != 0 && pos > 0);
        while (pos > 0 && kMax - pos < minDigits) tmp[--pos] = L'0';
        return Append(std::wstring_view(tmp + pos, kMax - pos));
    }
    WBuf& AppendInt(int64_t v) noexcept {
        if (v < 0) {
            Append(L'-');
            return AppendUInt(static_cast<uint64_t>(-(v + 1)) + 1);
        }
        return AppendUInt(static_cast<uint64_t>(v));
    }
    WBuf& AppendHex(uint64_t v, size_t minDigits = 1, bool upper = true) noexcept {
        const wchar_t* digits = upper ? L"0123456789ABCDEF" : L"0123456789abcdef";
        constexpr size_t kMax = 20;
        wchar_t tmp[kMax];
        size_t pos = kMax;
        do {
            tmp[--pos] = digits[v & 0xF];
            v >>= 4;
        } while (v != 0 && pos > 0);
        while (pos > 0 && kMax - pos < minDigits) tmp[--pos] = L'0';
        return Append(std::wstring_view(tmp + pos, kMax - pos));
    }
    // Call after writing into data() directly (e.g. from a Win32 API).
    void SyncLength() noexcept {
        d_[N - 1] = L'\0';
        len_ = ::wcslen(d_);
    }

private:
    wchar_t d_[N];
    size_t len_ = 0;
};
