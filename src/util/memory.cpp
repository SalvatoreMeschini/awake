// Global operator new/delete on top of malloc/free.
// The library versions throw std::bad_alloc, which drags exception machinery into a build that has none
// (notably libstdc++ on MinGW). Out of memory is fatal here: the process fails fast instead.
// ASan builds keep the sanitizer's own allocator hooks.
// (C) 2026 Salvatore Meschini. MIT License.
#if !defined(AWAKE_ASAN)

#include "win.h"
#include <cstddef>
#include <cstdlib>
#include <new>

namespace {
[[noreturn]] void OutOfMemory() {
    ::RaiseFailFastException(nullptr, nullptr, 0);
    std::abort();
}
void* Allocate(std::size_t n) {
    void* p = std::malloc(n ? n : 1);
    if (!p) OutOfMemory();
    return p;
}
}  // namespace

// SAL annotations match the CRT declarations (they expand to nothing outside MSVC /analyze).
#ifndef _Ret_notnull_
#define _Ret_notnull_
#endif
#ifndef _Ret_maybenull_
#define _Ret_maybenull_
#endif
#ifndef _Post_writable_byte_size_
#define _Post_writable_byte_size_(n)
#endif
#ifndef _Success_
#define _Success_(e)
#endif

_Ret_notnull_ _Post_writable_byte_size_(n) void* operator new(std::size_t n) { return Allocate(n); }
_Ret_notnull_ _Post_writable_byte_size_(n) void* operator new[](std::size_t n) { return Allocate(n); }
_Ret_maybenull_ _Success_(return != NULL)
    _Post_writable_byte_size_(n) void* operator new(std::size_t n, const std::nothrow_t&) noexcept {
    return std::malloc(n ? n : 1);
}
_Ret_maybenull_ _Success_(return != NULL)
    _Post_writable_byte_size_(n) void* operator new[](std::size_t n, const std::nothrow_t&) noexcept {
    return std::malloc(n ? n : 1);
}
void operator delete(void* p) noexcept { std::free(p); }
void operator delete[](void* p) noexcept { std::free(p); }
void operator delete(void* p, std::size_t) noexcept { std::free(p); }
void operator delete[](void* p, std::size_t) noexcept { std::free(p); }
void operator delete(void* p, const std::nothrow_t&) noexcept { std::free(p); }
void operator delete[](void* p, const std::nothrow_t&) noexcept { std::free(p); }

#endif

#if defined(__GLIBCXX__)
// libstdc++ reports precondition failures (e.g. string_view::substr out of range) by calling std::__throw_*.
// Their library definitions build and throw exception objects, which links in the whole EH runtime and the
// C++ demangler (about 200 KB). This build has no exceptions, so they fail fast instead.
#include "win.h"
#include <string_view>

namespace {
[[noreturn]] void ContractViolation() {
    ::RaiseFailFastException(nullptr, nullptr, 0);
    __builtin_trap();
}
}  // namespace

namespace std {
void __throw_out_of_range_fmt(const char*, ...) { ContractViolation(); }
void __throw_out_of_range(const char*) { ContractViolation(); }
void __throw_length_error(const char*) { ContractViolation(); }
void __throw_logic_error(const char*) { ContractViolation(); }
void __throw_invalid_argument(const char*) { ContractViolation(); }
void __throw_bad_alloc() { ContractViolation(); }
void __throw_bad_array_new_length() { ContractViolation(); }
}  // namespace std
#endif
