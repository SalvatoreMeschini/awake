// langcheck: reports missing, extra and empty keys, placeholder and mnemonic mismatches for each language file.
// Usage: langcheck <languages dir> [--write-template <en.ini>]
//   --write-template regenerates the English template from the embedded string table.
// Exit code: 0 = no missing keys or errors, 1 = problems found, 2 = usage error.
// (C) 2026 Salvatore Meschini. MIT License.
#include "core/i18n.h"
#include "core/ini.h"
#include "util/dynarray.h"
#include "util/handles.h"

#include <cstdio>
#include <cwchar>

namespace {

void Print(const wchar_t* fmt, std::wstring_view a = {}, std::wstring_view b = {}) {
    // Console output as UTF-8.
    wchar_t line[2048];
    std::swprintf(line, 2048, fmt, static_cast<int>(a.size()), a.data(), static_cast<int>(b.size()), b.data());
    DynArray<char> utf8;
    ini::EncodeUtf8(line, utf8);
    std::fwrite(utf8.data(), 1, utf8.size(), stdout);
}

// Bitmask of placeholders {0}..{9} used by a string.
unsigned Placeholders(std::wstring_view s) {
    unsigned m = 0;
    for (size_t i = 0; i + 2 < s.size(); ++i)
        if (s[i] == L'{' && s[i + 1] >= L'0' && s[i + 1] <= L'9' && s[i + 2] == L'}') m |= 1u << (s[i + 1] - L'0');
    return m;
}

int Mnemonics(std::wstring_view s) {
    int n = 0;
    for (size_t i = 0; i < s.size(); ++i) {
        if (s[i] != L'&') continue;
        if (i + 1 < s.size() && s[i + 1] == L'&') {
            ++i;
            continue;
        }
        ++n;
    }
    return n;
}

void KeyW(S id, wchar_t* out, size_t cap) {
    ::MultiByteToWideChar(CP_UTF8, 0, i18n::Key(id), -1, out, static_cast<int>(cap));
}

int CheckFile(const wchar_t* path, std::wstring_view code) {
    ini::Document doc;
    if (!doc.Load(path)) {
        Print(L"%.*ls: cannot read the file (missing, unreadable or over 256 KB)\n", code);
        return 1;
    }
    i18n::LangInfo info;
    if (!i18n::ReadHeader(doc, code, info)) {
        Print(L"%.*ls: ignored by Awake (needs [Language] and [Strings] and FormatVersion 1)\n", code);
        return 1;
    }
    int missing = 0, extra = 0, empty = 0, placeholder = 0, mnemonic = 0;
    for (size_t i = 0; i < i18n::kStringCount; ++i) {
        S id = static_cast<S>(i);
        wchar_t key[96];
        KeyW(id, key, 96);
        const wchar_t* v = doc.Get(L"Strings", key);
        std::wstring_view en = i18n::English(id);
        if (!v) {
            Print(L"%.*ls: missing key %.*ls\n", code, key);
            ++missing;
            continue;
        }
        std::wstring_view tv(v);
        if (tv.empty()) {
            Print(L"%.*ls: empty value for %.*ls\n", code, key);
            ++empty;
            continue;
        }
        if (Placeholders(tv) != Placeholders(en)) {
            Print(L"%.*ls: placeholder mismatch in %.*ls\n", code, key);
            ++placeholder;
        }
        if ((Mnemonics(en) > 0) != (Mnemonics(tv) > 0) || Mnemonics(tv) > 1) {
            Print(L"%.*ls: mnemonic (&) mismatch in %.*ls\n", code, key);
            ++mnemonic;
        }
    }
    for (size_t i = 0; i < doc.Count(); ++i) {
        ini::Entry e = doc.At(i);
        if (!EqualsI(e.section, L"Strings")) continue;
        S id;
        if (!i18n::FindId(e.key, id)) {
            Print(L"%.*ls: extra key %.*ls\n", code, e.key);
            ++extra;
        }
    }
    if (doc.MalformedLines() > 0) Print(L"%.*ls: malformed lines were skipped\n", code);
    wchar_t summary[256];
    std::swprintf(summary, 256, L"%%.*ls (%%.*ls): %d missing, %d extra, %d empty, %d placeholder, %d mnemonic\n",
                  missing, extra, empty, placeholder, mnemonic);
    Print(summary, code, info.name);
    return (missing + extra + empty + placeholder + mnemonic + doc.MalformedLines()) > 0 ? 1 : 0;
}

int WriteTemplate(const wchar_t* path) {
    ini::Writer w;
    w.Comment(L"Awake language file: English (template for translators)");
    w.Comment(L"Copy this file, rename it after your language tag (for example sk.ini),");
    w.Comment(L"translate every value in [Strings] and update [Language].");
    w.Comment(L"Values in [Strings] are taken literally up to the end of the line.");
    w.Comment(L"Escapes: \\n = new line, \\t = tab, \\\\ = backslash. {0}, {1} are placeholders.");
    w.Comment(L"An & marks the keyboard mnemonic; CJK languages use the \"\x8BBE\x7F6E(&S)\" style.");
    w.Blank();
    w.Section(L"Language");
    w.Value(L"Name", L"English");
    w.Value(L"EnglishName", L"English");
    w.Value(L"Locale", L"en-US");
    w.Value(L"Direction", L"LTR");
    w.Value(L"FormatVersion", L"1");
    w.Blank();
    w.Section(L"Strings");
    for (size_t i = 0; i < i18n::kStringCount; ++i) {
        wchar_t key[96];
        KeyW(static_cast<S>(i), key, 96);
        w.Value(key, i18n::English(static_cast<S>(i)));
    }
    return w.WriteAtomic(path) ? 0 : 1;
}

}  // namespace

int wmain(int argc, wchar_t** argv) {
    if (argc >= 4 && std::wcscmp(argv[2], L"--write-template") == 0) return WriteTemplate(argv[3]);
    if (argc < 2) {
        std::fputs("usage: langcheck <languages dir> [--write-template <en.ini>]\n", stderr);
        return 2;
    }
    const wchar_t* dir = argv[1];
    WBuf<1100> pattern(dir);
    pattern.Append(L"\\*.ini");
    WIN32_FIND_DATAW fd{};
    UniqueFindHandle find(::FindFirstFileExW(pattern.c_str(), FindExInfoBasic, &fd, FindExSearchNameMatch, nullptr, 0));
    if (!find) {
        std::fputs("langcheck: no language files found\n", stderr);
        return 1;
    }
    int bad = 0, files = 0;
    do {
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) continue;
        std::wstring_view file(fd.cFileName);
        if (file.size() <= 4) continue;
        std::wstring_view code = file.substr(0, file.size() - 4);
        WBuf<1100> path(dir);
        path.Append(L'\\').Append(file);
        bad += CheckFile(path.c_str(), code);
        ++files;
    } while (::FindNextFileW(find.Get(), &fd));
    std::printf("langcheck: %d file(s), %d with problems\n", files, bad);
    return bad == 0 ? 0 : 1;
}
