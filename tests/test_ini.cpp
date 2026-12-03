// INI parser tests.
// (C) 2026 Salvatore Meschini. MIT License.
#include "test.h"

#include "core/ini.h"
#include "util/wstr.h"

#include <cstring>

namespace {

bool Parse(ini::Document& d, const char* text) {
    return d.Parse({reinterpret_cast<const uint8_t*>(text), std::strlen(text)});
}

bool Eq(const wchar_t* a, const wchar_t* b) { return a && b && std::wstring_view(a) == std::wstring_view(b); }

}  // namespace

TEST(ini_basic_lf) {
    ini::Document d;
    CHECK(Parse(d, "[General]\nLanguage=it\nTheme = Dark \n"));
    CHECK(Eq(d.Get(L"General", L"Language"), L"it"));
    CHECK(Eq(d.Get(L"general", L"THEME"), L"Dark"));
    CHECK(d.Get(L"General", L"Missing") == nullptr);
    CHECK(d.HasSection(L"General"));
    CHECK(!d.HasSection(L"Other"));
    CHECK_EQ(d.MalformedLines(), 0);
}

TEST(ini_crlf_and_bom) {
    ini::Document d;
    CHECK(Parse(d, "\xEF\xBB\xBF[A]\r\nk=v\r\nk2=v2"));
    CHECK(Eq(d.Get(L"A", L"k"), L"v"));
    CHECK(Eq(d.Get(L"A", L"k2"), L"v2"));
    CHECK_EQ(d.Count(), size_t{2});
}

TEST(ini_comments) {
    ini::Document d;
    CHECK(Parse(d,
                "; comment\n# another\n[S]\nTheme=System    ; System | Light | Dark\nX=a;b\nY=a #b\n"
                "[Strings]\nmsg=Texte ; avec point-virgule\n"));
    CHECK(Eq(d.Get(L"S", L"Theme"), L"System"));
    CHECK(Eq(d.Get(L"S", L"X"), L"a;b"));
    CHECK(Eq(d.Get(L"S", L"Y"), L"a"));
    CHECK(Eq(d.Get(L"Strings", L"msg"), L"Texte ; avec point-virgule"));
}

TEST(ini_escapes) {
    ini::Document d;
    CHECK(Parse(d, "[S]\na=line1\\nline2\nb=tab\\there\nc=back\\\\slash\nd=keep\\q\ne=semi\\; colon\n"));
    CHECK(Eq(d.Get(L"S", L"a"), L"line1\nline2"));
    CHECK(Eq(d.Get(L"S", L"b"), L"tab\there"));
    CHECK(Eq(d.Get(L"S", L"c"), L"back\\slash"));
    CHECK(Eq(d.Get(L"S", L"d"), L"keep\\q"));
    CHECK(Eq(d.Get(L"S", L"e"), L"semi; colon"));
}

TEST(ini_duplicates_last_wins) {
    ini::Document d;
    CHECK(Parse(d, "[S]\nk=1\nk=2\n[T]\nk=3\n[S]\nk=4\n"));
    CHECK(Eq(d.Get(L"S", L"k"), L"4"));
    CHECK(Eq(d.Get(L"T", L"k"), L"3"));
}

TEST(ini_malformed_lines) {
    ini::Document d;
    CHECK(Parse(d, "[S\nk=1\n[T]\nno equals sign\n=novalue\nok=1\n"));
    CHECK_EQ(d.MalformedLines(), 3);
    CHECK(d.Get(L"S", L"k") == nullptr);  // keys under a broken header are ignored
    CHECK(Eq(d.Get(L"T", L"ok"), L"1"));
}

TEST(ini_empty_input) {
    ini::Document d;
    CHECK(Parse(d, ""));
    CHECK_EQ(d.Count(), size_t{0});
    CHECK(d.Parse({}));
}

TEST(ini_utf8_and_invalid_sequences) {
    ini::Document d;
    // Valid: "Ελληνικά" and a 4-byte emoji; invalid: lone continuation byte, overlong '/', surrogate, truncated.
    CHECK(Parse(d,
                "[S]\ng=\xCE\x95\xCE\xBB\nemoji=\xF0\x9F\x98\x80\nbad=a\x80z\nover=\xC0\xAF\nsur=\xED\xA0\x80x\ntrunc="
                "\xE2\x82"));
    CHECK(Eq(d.Get(L"S", L"g"), L"\x0395\x03BB"));
    CHECK(Eq(d.Get(L"S", L"emoji"), L"\xD83D\xDE00"));
    CHECK(Eq(d.Get(L"S", L"bad"), L"a\xFFFDz"));
    CHECK(Eq(d.Get(L"S", L"over"), L"\xFFFD\xFFFD"));
    CHECK(Eq(d.Get(L"S", L"sur"), L"\xFFFD\xFFFD\xFFFDx"));
    CHECK(Eq(d.Get(L"S", L"trunc"), L"\xFFFD"));
}

TEST(ini_nul_bytes) {
    ini::Document d;
    const char text[] = "[S]\nk=a\0b\n";
    CHECK(d.Parse({reinterpret_cast<const uint8_t*>(text), sizeof(text) - 1}));
    CHECK(Eq(d.Get(L"S", L"k"),
             L"a\xFFFD"
             L"b"));
}

TEST(ini_oversize_rejected) {
    DynArray<uint8_t> big;
    CHECK(big.resize(ini::kMaxFileSize + 1));
    for (auto& b : big) b = 'a';
    ini::Document d;
    CHECK(!d.Parse(big.span()));
    big.resize(ini::kMaxFileSize);
    CHECK(d.Parse(big.span()));
}

TEST(ini_fuzz_random_bytes) {
    // Random input must never crash and every returned string must be well-formed.
    uint32_t seed = 12345;
    auto next = [&] {
        seed = seed * 1664525u + 1013904223u;
        return seed >> 24;
    };
    const char alphabet[] = "[]=;#\\\r\n abcxyz\x80\xBF\xC3\xE2\xF0\xFF";
    DynArray<uint8_t> buf;
    for (int iter = 0; iter < 3000; ++iter) {
        size_t len = next() * 4 + next() % 7;
        buf.resize(len);
        for (size_t i = 0; i < len; ++i) {
            uint32_t r = next();
            buf[i] =
                (r & 1) ? static_cast<uint8_t>(alphabet[r % (sizeof(alphabet) - 1)]) : static_cast<uint8_t>(next());
        }
        ini::Document d;
        CHECK(d.Parse(buf.span()));
        for (size_t i = 0; i < d.Count(); ++i) {
            ini::Entry e = d.At(i);
            CHECK(!e.key.empty());
            for (wchar_t c : e.value) CHECK(c != 0);
        }
    }
}

TEST(ini_writer_roundtrip) {
    ini::Writer w;
    w.Comment(L"test");
    w.Section(L"S");
    w.Value(L"plain", L"value");
    w.Value(L"esc", L"a\\b\nc\td");
    w.Value(L"unicode", L"\x4E2D\x6587 \xD83D\xDE00");
    CHECK(w.Ok());
    auto bytes = w.Bytes();
    ini::Document d;
    CHECK(d.Parse({reinterpret_cast<const uint8_t*>(bytes.data()), bytes.size()}));
    CHECK(Eq(d.Get(L"S", L"plain"), L"value"));
    CHECK(Eq(d.Get(L"S", L"esc"), L"a\\b\nc\td"));
    CHECK(Eq(d.Get(L"S", L"unicode"), L"\x4E2D\x6587 \xD83D\xDE00"));
}

TEST(ini_atomic_write_and_load) {
    wchar_t dir[MAX_PATH];
    CHECK(::GetTempPathW(MAX_PATH, dir) > 0);
    WBuf<MAX_PATH + 32> path(dir);
    path.Append(L"awake_test.ini");
    ini::Writer w;
    w.Section(L"X");
    w.Value(L"k", L"v");
    CHECK(w.WriteAtomic(path.c_str()));
    ini::Document d;
    CHECK(d.Load(path.c_str()));
    CHECK(Eq(d.Get(L"X", L"k"), L"v"));
    ::DeleteFileW(path.c_str());
    CHECK(!d.Load(path.c_str()));
}
