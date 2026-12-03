// Language matching, loading and formatting tests.
// (C) 2026 Salvatore Meschini. MIT License.
#include "test.h"

#include "core/i18n.h"
#include "core/ini.h"

#include <cstring>

namespace {

const std::wstring_view kAll[] = {L"en", L"it",      L"es",      L"es-419", L"fr",    L"de",    L"nl",
                                  L"el", L"zh-Hans", L"zh-Hant", L"ar",     L"pt-PT", L"pt-BR", L"ru",
                                  L"uk", L"sv",      L"fi",      L"da",     L"nb"};

std::wstring_view Pick(std::initializer_list<std::wstring_view> prefs,
                       std::span<const std::wstring_view> avail = kAll) {
    static wchar_t out[32];
    i18n::Match({prefs.begin(), prefs.size()}, avail, out, 32);
    return out;
}

bool Load(const char* text, const wchar_t* code) {
    ini::Document d;
    d.Parse({reinterpret_cast<const uint8_t*>(text), std::strlen(text)});
    return i18n::LoadFromDocument(d, code);
}

}  // namespace

TEST(i18n_match_exact_and_base) {
    CHECK(Pick({L"it-IT"}) == L"it");
    CHECK(Pick({L"it"}) == L"it");
    CHECK(Pick({L"de-CH", L"fr-FR"}) == L"de");
    CHECK(Pick({L"EL-gr"}) == L"el");
    CHECK(Pick({L"ru-RU"}) == L"ru");
    CHECK(Pick({L"ar-EG"}) == L"ar");
    CHECK(Pick({L"en-GB"}) == L"en");
}

TEST(i18n_match_chinese) {
    CHECK(Pick({L"zh-CN"}) == L"zh-Hans");
    CHECK(Pick({L"zh-SG"}) == L"zh-Hans");
    CHECK(Pick({L"zh-Hans-HK"}) == L"zh-Hans");
    CHECK(Pick({L"zh-TW"}) == L"zh-Hant");
    CHECK(Pick({L"zh-HK"}) == L"zh-Hant");
    CHECK(Pick({L"zh-MO"}) == L"zh-Hant");
    CHECK(Pick({L"zh-Hant-TW"}) == L"zh-Hant");
    CHECK(Pick({L"zh-hans"}) == L"zh-Hans");
}

TEST(i18n_match_portuguese) {
    CHECK(Pick({L"pt-BR"}) == L"pt-BR");
    CHECK(Pick({L"pt-PT"}) == L"pt-PT");
    CHECK(Pick({L"pt-AO"}) == L"pt-PT");
    CHECK(Pick({L"pt-MZ"}) == L"pt-PT");
    CHECK(Pick({L"pt"}) == L"pt-PT");
}

TEST(i18n_match_spanish) {
    CHECK(Pick({L"es-ES"}) == L"es");
    CHECK(Pick({L"es"}) == L"es");
    CHECK(Pick({L"es-GQ"}) == L"es");
    CHECK(Pick({L"es-419"}) == L"es-419");
    CHECK(Pick({L"es-MX"}) == L"es-419");
    CHECK(Pick({L"es-AR"}) == L"es-419");
    CHECK(Pick({L"es-US"}) == L"es-419");
    CHECK(Pick({L"ES-co"}) == L"es-419");
    const std::wstring_view noLatam[] = {L"en", L"es"};
    CHECK(Pick({L"es-MX"}, noLatam) == L"es");  // mapping target missing -> base language
}

TEST(i18n_match_nordic) {
    CHECK(Pick({L"sv-SE"}) == L"sv");
    CHECK(Pick({L"sv-FI"}) == L"sv");
    CHECK(Pick({L"fi-FI"}) == L"fi");
    CHECK(Pick({L"da-DK"}) == L"da");
    CHECK(Pick({L"nb-NO"}) == L"nb");
    CHECK(Pick({L"nn-NO"}) == L"nb");
    CHECK(Pick({L"no"}) == L"nb");
    CHECK(Pick({L"uk-UA"}) == L"uk");
}

TEST(i18n_match_shipped_base_languages) {
    const std::wstring_view avail[] = {L"en", L"pl", L"cs", L"hu", L"ro", L"he", L"th", L"ms"};
    CHECK(Pick({L"pl-PL"}, avail) == L"pl");
    CHECK(Pick({L"cs-CZ"}, avail) == L"cs");
    CHECK(Pick({L"hu-HU"}, avail) == L"hu");
    CHECK(Pick({L"ro-MD"}, avail) == L"ro");
    CHECK(Pick({L"he-IL"}, avail) == L"he");
    CHECK(Pick({L"th-TH"}, avail) == L"th");
    CHECK(Pick({L"ms-SG"}, avail) == L"ms");
}

TEST(i18n_match_fallback) {
    CHECK(Pick({L"cy-GB", L"eu-ES"}) == L"en");
    CHECK(Pick({}) == L"en");
    CHECK(Pick({L"cy-GB", L"es-MX"}) == L"es-419");  // the first language that matches wins
    const std::wstring_view few[] = {L"en", L"it"};
    CHECK(Pick({L"zh-CN"}, few) == L"en");  // mapping target missing
    CHECK(Pick({L"pt-BR"}, few) == L"en");
    CHECK(Pick({L"nn-NO"}, few) == L"en");
}

TEST(i18n_format_placeholders) {
    wchar_t out[64];
    const std::wstring_view args[] = {L"A", L"B"};
    i18n::Format(out, 64, L"{1} before {0}", args);
    CHECK(std::wstring_view(out) == L"B before A");
    i18n::Format(out, 64, L"{0}{0} {2} {x} {", args);
    CHECK(std::wstring_view(out) == L"AA {2} {x} {");
    i18n::Format(out, 5, L"{0}{0}{0}{0}{0}{0}", args);
    CHECK(std::wstring_view(out) == L"AAAA");  // truncated, still terminated
    WBuf<64> b;
    i18n::Fmt(b, L"Awake: Active, {0} left", L"1 h 12 min");
    CHECK(b.view() == L"Awake: Active, 1 h 12 min left");
}

TEST(i18n_strip_mnemonic) {
    wchar_t out[64];
    i18n::StripMnemonic(L"Se&ttings\x2026", out, 64);
    CHECK(std::wstring_view(out) == L"Settings\x2026");
    i18n::StripMnemonic(L"\x8BBE\x7F6E(&T)\x2026", out, 64);
    CHECK(std::wstring_view(out) == L"\x8BBE\x7F6E\x2026");
    i18n::StripMnemonic(L"A && B", out, 64);
    CHECK(std::wstring_view(out) == L"A & B");
}

TEST(i18n_load_and_fallback) {
    CHECK(
        Load("[Language]\nName=Test\nLocale=xx-XX\nDirection=RTL\nFormatVersion=1\n[Strings]\nmenu.active=Attivo\n"
             "menu.exit=\nunknown.key=zzz\nmenu.active=Attivo2\n",
             L"xx"));
    CHECK(std::wstring_view(i18n::Tr(S::MenuActive)) == L"Attivo2");                  // the last duplicate wins
    CHECK(std::wstring_view(i18n::Tr(S::MenuExit)) == i18n::English(S::MenuExit));    // empty -> English
    CHECK(std::wstring_view(i18n::Tr(S::MenuAbout)) == i18n::English(S::MenuAbout));  // missing -> English
    CHECK(i18n::IsRtl());
    CHECK(std::wstring_view(i18n::Current().name) == L"Test");
    CHECK(std::wstring_view(i18n::Current().locale) == L"xx-XX");
    i18n::LoadEnglish();
    CHECK(!i18n::IsRtl());
    CHECK(std::wstring_view(i18n::Tr(S::MenuActive)) == L"&Active");
}

TEST(i18n_rejects_bad_files) {
    CHECK(!Load("[Strings]\nmenu.active=x\n", L"xx"));                               // no [Language]
    CHECK(!Load("[Language]\nName=X\n", L"xx"));                                     // no [Strings]
    CHECK(!Load("[Language]\nFormatVersion=2\n[Strings]\nmenu.active=x\n", L"xx"));  // newer format
    CHECK(!Load("[Language]\nFormatVersion=abc\n[Strings]\nmenu.active=x\n", L"xx"));
    CHECK(!Load("[Language]\n[Strings]\n", L"bad name"));     // invalid code
    CHECK(Load("[Language]\n[Strings]\n", L"yy"));            // minimal but valid
    CHECK(std::wstring_view(i18n::Current().name) == L"yy");  // Name falls back to code
    i18n::LoadEnglish();
}

TEST(i18n_keys_unique) {
    for (size_t i = 0; i < i18n::kStringCount; ++i)
        for (size_t j = i + 1; j < i18n::kStringCount; ++j)
            CHECK(std::strcmp(i18n::Key(static_cast<S>(i)), i18n::Key(static_cast<S>(j))) != 0);
}

TEST(i18n_en_ini_matches_embedded_table) {
    // Run from the repository root (build.cmd test does this).
    ini::Document d;
    CHECK(d.Load(L"languages\\en.ini"));
    size_t strings = 0;
    for (size_t i = 0; i < d.Count(); ++i) {
        ini::Entry e = d.At(i);
        if (e.section != L"Strings") continue;
        ++strings;
        S id;
        CHECK(i18n::FindId(e.key, id));
        if (i18n::FindId(e.key, id)) CHECK(e.value == std::wstring_view(i18n::English(id)));
    }
    CHECK_EQ(strings, i18n::kStringCount);
    for (size_t i = 0; i < i18n::kStringCount; ++i) {
        wchar_t key[96];
        ::MultiByteToWideChar(CP_UTF8, 0, i18n::Key(static_cast<S>(i)), -1, key, 96);
        const wchar_t* v = d.Get(L"Strings", key);
        CHECK(v != nullptr);
    }
    i18n::LangInfo info;
    CHECK(i18n::ReadHeader(d, L"en", info));
    CHECK(!info.rtl);
}

TEST(i18n_discover_shipped_languages) {
    i18n::LangInfo langs[i18n::kMaxLanguages];
    int n = i18n::Discover(L"languages", langs, i18n::kMaxLanguages);
    CHECK_EQ(n, 35);
    CHECK(std::wstring_view(langs[0].code) == L"en");
    bool arRtl = false;
    for (int i = 0; i < n; ++i)
        if (std::wstring_view(langs[i].code) == L"ar") arRtl = langs[i].rtl;
    CHECK(arRtl);
}

TEST(i18n_match_every_shipped_locale) {
    // Each shipped language is picked for the Windows display language named in its own Locale.
    i18n::LangInfo langs[i18n::kMaxLanguages];
    const int n = i18n::Discover(L"languages", langs, i18n::kMaxLanguages);
    std::wstring_view codes[i18n::kMaxLanguages];
    for (int i = 0; i < n; ++i) codes[i] = langs[i].code;
    const std::span<const std::wstring_view> avail(codes, static_cast<size_t>(n));
    for (int i = 0; i < n; ++i) {
        const bool picked = Pick({langs[i].locale}, avail) == langs[i].code;
        if (!picked) std::printf("    %ls (%ls) is not picked\n", langs[i].code, langs[i].locale);
        CHECK(picked);
    }
}
