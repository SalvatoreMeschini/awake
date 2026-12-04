// UTF-8 INI parser and writer shared by the settings file and the language files.
// (C) 2026 Salvatore Meschini. MIT License.
#pragma once

#include "util/win.h"
#include "util/dynarray.h"
#include <cstdint>
#include <span>
#include <string_view>

namespace ini {

constexpr size_t kMaxFileSize = 256 * 1024;

// Decodes UTF-8 into UTF-16. Invalid sequences and NUL bytes become U+FFFD. Appends to 'out'.
bool DecodeUtf8(std::span<const uint8_t> in, DynArray<wchar_t>& out);
// Encodes UTF-16 into UTF-8 (unpaired surrogates become U+FFFD). Appends to 'out'.
bool EncodeUtf8(std::wstring_view in, DynArray<char>& out);

struct Entry {
    std::wstring_view section;
    std::wstring_view key;
    std::wstring_view value;
};

struct ParseOptions {
    // Values in this section are taken literally to the end of the line (no inline comments),
    // because translations may legitimately contain " ;" (French typography, for example).
    const wchar_t* literalSection = L"Strings";
};

class Document {
public:
    Document() = default;
    Document(const Document&) = delete;
    Document& operator=(const Document&) = delete;

    // Parses UTF-8 text (BOM optional, CRLF or LF). Returns false only when the input is over the size limit
    // or memory runs out; malformed lines are skipped and counted in MalformedLines().
    bool Parse(std::span<const uint8_t> utf8, const ParseOptions& opt = {});
    // Reads and parses a file. Returns false if the file is missing, unreadable or too large; 'error' (optional)
    // receives the Win32 error (ERROR_FILE_NOT_FOUND, ERROR_SHARING_VIOLATION, ERROR_FILE_TOO_LARGE, ...).
    bool Load(const wchar_t* path, const ParseOptions& opt = {}, DWORD* error = nullptr);

    size_t Count() const noexcept { return entries_.size(); }
    Entry At(size_t i) const noexcept;
    // Returns the value of the last occurrence of section/key, or nullptr.
    const wchar_t* Get(std::wstring_view section, std::wstring_view key) const noexcept;
    bool HasSection(std::wstring_view section) const noexcept;
    int MalformedLines() const noexcept { return malformed_; }

private:
    struct RawEntry {
        uint32_t section, sectionLen, key, keyLen, value, valueLen;
    };
    // Appends 's' and a terminator to text_; 'off' receives where it starts. False when memory runs out.
    bool Store(std::wstring_view s, uint32_t& off);

    DynArray<wchar_t> text_;  // all strings, each NUL-terminated
    DynArray<RawEntry> entries_;
    DynArray<uint32_t> sections_;  // offsets (into text_) of every section header seen, as {offset,len} pairs
    int malformed_ = 0;
};

class Writer {
public:
    void Comment(std::wstring_view text);
    void Section(std::wstring_view name);
    void Value(std::wstring_view key, std::wstring_view value);
    void Blank();
    std::span<const char> Bytes() const noexcept { return buf_.span(); }
    bool Ok() const noexcept { return ok_; }

    // Writes to "<path>.tmp" and renames it over 'path' (MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH).
    bool WriteAtomic(const wchar_t* path) const;

private:
    void Raw(std::wstring_view s);
    DynArray<char> buf_;
    bool ok_ = true;
};

// Reads a whole file (up to maxBytes). Returns false if missing, unreadable or larger than maxBytes.
bool ReadFileBytes(const wchar_t* path, size_t maxBytes, DynArray<uint8_t>& out, DWORD* error = nullptr);

}  // namespace ini
