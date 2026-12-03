// Internationalisation: embedded English table, language files, matching and placeholder formatting.
// (C) 2026 Salvatore Meschini. MIT License.
#pragma once

#include "util/win.h"
#include "util/wstr.h"
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

namespace ini {
class Document;
}

enum class S : uint16_t {
#define X(id, key, text) id,
#include "core/strings_en.inc"
#undef X
    Count_
};

namespace i18n {

constexpr size_t kStringCount = static_cast<size_t>(S::Count_);
constexpr int kFormatVersion = 1;
constexpr int kMaxLanguages = 64;

struct LangInfo {
    wchar_t code[24] = L"en";       // file name without extension ("en" = embedded English)
    wchar_t name[64] = L"English";  // native name
    wchar_t englishName[64] = L"English";
    wchar_t locale[LOCALE_NAME_MAX_LENGTH] = L"en-US";
    bool rtl = false;
};

// Current translation, falling back to English for missing or empty keys.
const wchar_t* Tr(S id);
const wchar_t* English(S id);
const char* Key(S id);
bool FindId(std::wstring_view key, S& id);

// Reads [Language] from a parsed language file. Returns false when the file must be ignored
// (no [Language] or [Strings] section, or an unsupported FormatVersion).
bool ReadHeader(const ini::Document& doc, std::wstring_view code, LangInfo& out);
bool IsValidCode(std::wstring_view code);

// Lists the embedded English plus every valid file in 'dir'. English is first; the rest are sorted by native name.
int Discover(const wchar_t* dir, LangInfo* out, int max);

// Loads a language ("en" or a file in 'dir'). On any failure English is used and false is returned.
bool Load(const wchar_t* dir, std::wstring_view code);
// Loads from an already parsed document (used by tests).
bool LoadFromDocument(const ini::Document& doc, std::wstring_view code);
void LoadEnglish();
const LangInfo& Current();
bool IsRtl();

// Picks the best available language for the user's preferred UI languages (in order).
// Exact match first, then script/region mapping (zh-Hans/zh-Hant, pt-BR/pt-PT, es-419,
// no/nn -> nb), then the base language, else "en".
void Match(std::span<const std::wstring_view> preferred, std::span<const std::wstring_view> available, wchar_t* out,
           size_t cap);
// Uses GetUserPreferredUILanguages and the languages found in 'dir'.
void DetectInitial(const wchar_t* dir, wchar_t* out, size_t cap);

// Replaces {0}..{9} with args. Unknown or out-of-range placeholders are copied unchanged.
size_t Format(wchar_t* out, size_t cap, std::wstring_view pattern, std::span<const std::wstring_view> args);

template <size_t N, typename... A>
void Fmt(WBuf<N>& out, std::wstring_view pattern, const A&... args) {
    const std::wstring_view list[] = {std::wstring_view(args)...};
    Format(out.data(), N, pattern, list);
    out.SyncLength();
}

template <size_t N, typename... A>
void FmtId(WBuf<N>& out, S id, const A&... args) {
    Fmt(out, Tr(id), args...);
}

// Removes '&' mnemonics (and a trailing CJK "(&X)") for use in places that do not show mnemonics.
void StripMnemonic(std::wstring_view in, wchar_t* out, size_t cap);

}  // namespace i18n
