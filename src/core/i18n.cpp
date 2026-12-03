// Internationalisation.
// (C) 2026 Salvatore Meschini. MIT License.
#include "core/i18n.h"

#include "core/ini.h"
#include "util/dynarray.h"
#include "util/handles.h"

namespace i18n {

namespace {

const wchar_t* const kEnglish[] = {
#define X(id, key, text) text,
#include "core/strings_en.inc"
#undef X
};

const char* const kKeys[] = {
#define X(id, key, text) key,
#include "core/strings_en.inc"
#undef X
};

static_assert(sizeof(kEnglish) / sizeof(kEnglish[0]) == kStringCount, "string table mismatch");

constexpr uint32_t kMissing = 0xFFFFFFFFu;

struct State {
    LangInfo info;
    DynArray<wchar_t> arena;
    uint32_t offsets[kStringCount];
};

State g_state = [] {
    State s;
    for (auto& o : s.offsets) o = kMissing;
    return s;
}();

bool KeyEquals(const char* a, std::wstring_view b) {
    size_t i = 0;
    for (; a[i] != '\0'; ++i) {
        if (i >= b.size()) return false;
        wchar_t ca = static_cast<wchar_t>(static_cast<unsigned char>(a[i]));
        wchar_t cb = b[i];
        if (ca >= L'A' && ca <= L'Z') ca = static_cast<wchar_t>(ca + 32);
        if (cb >= L'A' && cb <= L'Z') cb = static_cast<wchar_t>(cb + 32);
        if (ca != cb) return false;
    }
    return i == b.size();
}

void Lower(std::wstring_view in, wchar_t* out, size_t cap) {
    size_t n = CopyStr(out, cap, in);
    for (size_t i = 0; i < n; ++i)
        if (out[i] >= L'A' && out[i] <= L'Z') out[i] = static_cast<wchar_t>(out[i] + 32);
}

// True for a lower-case Spanish tag from Latin America or the United States (es-MX, es-AR, es-419, es-US...).
bool IsLatinAmericanSpanish(std::wstring_view p) {
    if (!p.starts_with(L"es-")) return false;
    std::wstring_view region = p.substr(3);
    if (const size_t dash = region.find(L'-'); dash != std::wstring_view::npos) region = region.substr(0, dash);
    static constexpr std::wstring_view kRegions[] = {L"419", L"ar", L"bo", L"cl", L"co", L"cr", L"cu",
                                                     L"do",  L"ec", L"gt", L"hn", L"mx", L"ni", L"pa",
                                                     L"pe",  L"pr", L"py", L"sv", L"us", L"uy", L"ve"};
    for (std::wstring_view r : kRegions)
        if (region == r) return true;
    return false;
}

}  // namespace

const wchar_t* English(S id) {
    auto i = static_cast<size_t>(id);
    return i < kStringCount ? kEnglish[i] : L"";
}

const char* Key(S id) {
    auto i = static_cast<size_t>(id);
    return i < kStringCount ? kKeys[i] : "";
}

const wchar_t* Tr(S id) {
    auto i = static_cast<size_t>(id);
    if (i >= kStringCount) return L"";
    uint32_t off = g_state.offsets[i];
    if (off == kMissing || off >= g_state.arena.size()) return kEnglish[i];
    return g_state.arena.data() + off;
}

bool FindId(std::wstring_view key, S& id) {
    for (size_t i = 0; i < kStringCount; ++i) {
        if (KeyEquals(kKeys[i], key)) {
            id = static_cast<S>(i);
            return true;
        }
    }
    return false;
}

bool IsValidCode(std::wstring_view code) {
    if (code.empty() || code.size() >= 24) return false;
    for (wchar_t c : code) {
        bool ok =
            (c >= L'a' && c <= L'z') || (c >= L'A' && c <= L'Z') || (c >= L'0' && c <= L'9') || c == L'-' || c == L'_';
        if (!ok) return false;
    }
    return true;
}

bool ReadHeader(const ini::Document& doc, std::wstring_view code, LangInfo& out) {
    if (!IsValidCode(code) || !doc.HasSection(L"Language") || !doc.HasSection(L"Strings")) return false;
    LangInfo info;
    CopyStr(info.code, std::size(info.code), code);
    if (const wchar_t* v = doc.Get(L"Language", L"FormatVersion")) {
        uint32_t ver = 0;
        if (!ParseUInt(Trim(v), 1000000, ver) || ver == 0 || ver > static_cast<uint32_t>(kFormatVersion)) return false;
    }
    const wchar_t* name = doc.Get(L"Language", L"Name");
    CopyStr(info.name, std::size(info.name), (name && *name) ? std::wstring_view(name) : code);
    const wchar_t* en = doc.Get(L"Language", L"EnglishName");
    CopyStr(info.englishName, std::size(info.englishName), (en && *en) ? std::wstring_view(en) : info.name);
    const wchar_t* loc = doc.Get(L"Language", L"Locale");
    CopyStr(info.locale, std::size(info.locale), (loc && *loc) ? std::wstring_view(loc) : code);
    const wchar_t* dir = doc.Get(L"Language", L"Direction");
    info.rtl = dir && EqualsI(Trim(dir), L"RTL");
    out = info;
    return true;
}

int Discover(const wchar_t* dir, LangInfo* out, int max) {
    if (max <= 0) return 0;
    out[0] = LangInfo{};
    int count = 1;
    if (!dir || !*dir) return count;

    WBuf<1100> pattern(dir);
    pattern.Append(L"\\*.ini");
    WIN32_FIND_DATAW fd{};
    UniqueFindHandle find(::FindFirstFileExW(pattern.c_str(), FindExInfoBasic, &fd, FindExSearchNameMatch, nullptr, 0));
    if (!find) return count;
    do {
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) continue;
        std::wstring_view file(fd.cFileName);
        if (file.size() <= 4 || !EqualsI(file.substr(file.size() - 4), L".ini")) continue;
        std::wstring_view code = file.substr(0, file.size() - 4);
        if (EqualsI(code, L"en") || !IsValidCode(code)) continue;
        bool dup = false;
        for (int i = 0; i < count; ++i) dup = dup || EqualsI(out[i].code, code);
        if (dup) continue;

        WBuf<1100> path(dir);
        path.Append(L'\\').Append(file);
        ini::Document doc;
        LangInfo info;
        if (!doc.Load(path.c_str()) || !ReadHeader(doc, code, info)) continue;
        if (count < max) out[count++] = info;
    } while (::FindNextFileW(find.Get(), &fd));

    // Insertion sort by native name (a handful of entries; std::sort would add kilobytes).
    for (int i = 2; i < count; ++i) {
        LangInfo key = out[i];
        int j = i - 1;
        while (j >= 1 && ::CompareStringEx(LOCALE_NAME_INVARIANT, LINGUISTIC_IGNORECASE, key.name, -1, out[j].name, -1,
                                           nullptr, nullptr, 0) == CSTR_LESS_THAN) {
            out[j + 1] = out[j];
            --j;
        }
        out[j + 1] = key;
    }
    return count;
}

void LoadEnglish() {
    g_state.info = LangInfo{};
    g_state.arena.reset();
    for (auto& o : g_state.offsets) o = kMissing;
}

bool LoadFromDocument(const ini::Document& doc, std::wstring_view code) {
    LangInfo info;
    if (!ReadHeader(doc, code, info)) {
        LoadEnglish();
        return false;
    }
    LoadEnglish();
    g_state.info = info;
    for (size_t i = 0; i < doc.Count(); ++i) {
        ini::Entry e = doc.At(i);
        if (!EqualsI(e.section, L"Strings") || e.value.empty()) continue;
        S id;
        if (!FindId(e.key, id)) continue;  // unknown keys are ignored
        auto off = static_cast<uint32_t>(g_state.arena.size());
        if (!g_state.arena.append(e.value.data(), e.value.size()) || !g_state.arena.push_back(L'\0')) {
            LoadEnglish();
            return false;
        }
        g_state.offsets[static_cast<size_t>(id)] = off;  // the last duplicate wins
    }
    return true;
}

bool Load(const wchar_t* dir, std::wstring_view code) {
    if (EqualsI(code, L"en") || !IsValidCode(code) || !dir) {
        LoadEnglish();
        return EqualsI(code, L"en");
    }
    WBuf<1100> path(dir);
    path.Append(L'\\').Append(code).Append(L".ini");
    ini::Document doc;
    if (!doc.Load(path.c_str())) {
        LoadEnglish();
        return false;
    }
    return LoadFromDocument(doc, code);
}

const LangInfo& Current() { return g_state.info; }
bool IsRtl() { return g_state.info.rtl; }

void Match(std::span<const std::wstring_view> preferred, std::span<const std::wstring_view> available, wchar_t* out,
           size_t cap) {
    auto has = [&](std::wstring_view code) -> const std::wstring_view* {
        for (const auto& a : available)
            if (EqualsI(a, code)) return &a;
        return nullptr;
    };
    for (std::wstring_view pref : preferred) {
        pref = Trim(pref);
        if (pref.empty()) continue;
        // 1. Exact match.
        if (const auto* a = has(pref)) {
            CopyStr(out, cap, *a);
            return;
        }
        // 2. Script or region mapping.
        wchar_t low[LOCALE_NAME_MAX_LENGTH];
        Lower(pref, low, std::size(low));
        std::wstring_view p(low);
        std::wstring_view mapped;
        if (p == L"zh-cn" || p == L"zh-sg" || p.starts_with(L"zh-hans")) mapped = L"zh-Hans";
        else if (p == L"zh-tw" || p == L"zh-hk" || p == L"zh-mo" || p.starts_with(L"zh-hant")) mapped = L"zh-Hant";
        else if (p == L"zh") mapped = L"zh-Hans";
        else if (p == L"pt-br") mapped = L"pt-BR";
        else if (p == L"pt" || p.starts_with(L"pt-")) mapped = L"pt-PT";
        else if (IsLatinAmericanSpanish(p)) mapped = L"es-419";
        else if (p == L"no" || p.starts_with(L"no-") || p == L"nn" || p.starts_with(L"nn-")) mapped = L"nb";
        if (!mapped.empty()) {
            if (const auto* a = has(mapped)) {
                CopyStr(out, cap, *a);
                return;
            }
        }
        // 3. Base language.
        size_t dash = p.find(L'-');
        if (dash != std::wstring_view::npos) {
            if (const auto* a = has(pref.substr(0, dash))) {
                CopyStr(out, cap, *a);
                return;
            }
        }
    }
    CopyStr(out, cap, L"en");
}

void DetectInitial(const wchar_t* dir, wchar_t* out, size_t cap) {
    DynArray<LangInfo> langs;  // on the heap: 64 entries are about 30 KB
    if (!langs.resize(kMaxLanguages)) {
        CopyStr(out, cap, L"en");
        return;
    }
    const int n = Discover(dir, langs.data(), kMaxLanguages);
    std::wstring_view avail[kMaxLanguages];
    for (int i = 0; i < n; ++i) avail[i] = langs[static_cast<size_t>(i)].code;

    ULONG num = 0, len = 0;
    std::wstring_view prefs[16];
    size_t np = 0;
    DynArray<wchar_t> buf;
    if (::GetUserPreferredUILanguages(MUI_LANGUAGE_NAME, &num, nullptr, &len) && len > 0 && buf.resize(len) &&
        ::GetUserPreferredUILanguages(MUI_LANGUAGE_NAME, &num, buf.data(), &len)) {
        const wchar_t* p = buf.data();
        const wchar_t* end = buf.data() + buf.size();
        while (p < end && *p && np < std::size(prefs)) {
            std::wstring_view s(p);
            prefs[np++] = s;
            p += s.size() + 1;
        }
    }
    Match({prefs, np}, {avail, static_cast<size_t>(n)}, out, cap);
}

size_t Format(wchar_t* out, size_t cap, std::wstring_view pattern, std::span<const std::wstring_view> args) {
    if (cap == 0) return 0;
    size_t n = 0;
    auto put = [&](std::wstring_view s) {
        for (wchar_t c : s) {
            if (n + 1 >= cap) return;
            out[n++] = c;
        }
    };
    for (size_t i = 0; i < pattern.size(); ++i) {
        wchar_t c = pattern[i];
        if (c == L'{' && i + 2 < pattern.size() && pattern[i + 1] >= L'0' && pattern[i + 1] <= L'9' &&
            pattern[i + 2] == L'}') {
            size_t idx = static_cast<size_t>(pattern[i + 1] - L'0');
            if (idx < args.size()) {
                put(args[idx]);
                i += 2;
                continue;
            }
        }
        put({&c, 1});
    }
    out[n] = L'\0';
    return n;
}

void StripMnemonic(std::wstring_view in, wchar_t* out, size_t cap) {
    if (cap == 0) return;
    size_t n = 0;
    for (size_t i = 0; i < in.size(); ++i) {
        // CJK style "(&X)": drop the whole group.
        if (in[i] == L'(' && i + 3 < in.size() && in[i + 1] == L'&' && in[i + 3] == L')') {
            i += 3;
            continue;
        }
        if (in[i] == L'&') {
            if (i + 1 < in.size() && in[i + 1] == L'&') {
                if (n + 1 < cap) out[n++] = L'&';
                ++i;
            }
            continue;
        }
        if (n + 1 < cap) out[n++] = in[i];
    }
    out[n] = L'\0';
}

}  // namespace i18n
