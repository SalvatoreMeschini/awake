// UTF-8 INI parser and writer.
// (C) 2026 Salvatore Meschini. MIT License.
#include "core/ini.h"

#include "util/handles.h"
#include "util/wstr.h"

namespace ini {

namespace {

constexpr wchar_t kReplacement = 0xFFFD;

bool PushCodePoint(uint32_t cp, DynArray<wchar_t>& out) {
    if (cp >= 0x10000) {
        cp -= 0x10000;
        wchar_t pair[2] = {static_cast<wchar_t>(0xD800 + (cp >> 10)), static_cast<wchar_t>(0xDC00 + (cp & 0x3FF))};
        return out.append(pair, 2);
    }
    return out.push_back(static_cast<wchar_t>(cp));
}

// Removes an inline comment: ';' or '#' preceded by whitespace.
std::wstring_view StripInlineComment(std::wstring_view v) {
    for (size_t i = 1; i < v.size(); ++i) {
        if ((v[i] == L';' || v[i] == L'#') && (v[i - 1] == L' ' || v[i - 1] == L'\t')) return v.substr(0, i);
    }
    return v;
}

}  // namespace

bool DecodeUtf8(std::span<const uint8_t> in, DynArray<wchar_t>& out) {
    if (!out.reserve(out.size() + in.size() + 1)) return false;
    const size_t n = in.size();
    size_t i = 0;
    while (i < n) {
        const uint8_t b = in[i];
        if (b < 0x80) {
            if (!out.push_back(b == 0 ? kReplacement : static_cast<wchar_t>(b))) return false;
            ++i;
            continue;
        }
        size_t len;
        uint32_t cp;
        uint8_t lo = 0x80, hi = 0xBF;
        if (b >= 0xC2 && b <= 0xDF) {
            len = 2;
            cp = b & 0x1Fu;
        } else if (b >= 0xE0 && b <= 0xEF) {
            len = 3;
            cp = b & 0x0Fu;
            if (b == 0xE0) lo = 0xA0;  // no overlong forms
            if (b == 0xED) hi = 0x9F;  // no surrogates
        } else if (b >= 0xF0 && b <= 0xF4) {
            len = 4;
            cp = b & 0x07u;
            if (b == 0xF0) lo = 0x90;  // no overlong forms
            if (b == 0xF4) hi = 0x8F;  // nothing above U+10FFFF
        } else {
            if (!out.push_back(kReplacement)) return false;
            ++i;
            continue;
        }
        size_t j = 1;
        for (; j < len; ++j) {
            if (i + j >= n) break;
            const uint8_t c = in[i + j];
            const uint8_t cl = j == 1 ? lo : 0x80, ch = j == 1 ? hi : 0xBF;
            if (c < cl || c > ch) break;
            cp = (cp << 6) | (c & 0x3Fu);
        }
        if (j < len) {
            // Replace the maximal invalid subpart with a single U+FFFD.
            if (!out.push_back(kReplacement)) return false;
            i += j;
            continue;
        }
        i += len;
        if (!PushCodePoint(cp, out)) return false;
    }
    return true;
}

bool EncodeUtf8(std::wstring_view in, DynArray<char>& out) {
    const size_t n = in.size();
    for (size_t i = 0; i < n; ++i) {
        uint32_t cp = in[i];
        if (cp >= 0xD800 && cp <= 0xDBFF && i + 1 < n && in[i + 1] >= 0xDC00 && in[i + 1] <= 0xDFFF) {
            cp = 0x10000 + ((cp - 0xD800) << 10) + (static_cast<uint32_t>(in[i + 1]) - 0xDC00);
            ++i;
        } else if (cp >= 0xD800 && cp <= 0xDFFF) {
            cp = kReplacement;
        }
        char buf[4];
        size_t len;
        if (cp < 0x80) {
            buf[0] = static_cast<char>(cp);
            len = 1;
        } else if (cp < 0x800) {
            buf[0] = static_cast<char>(0xC0 | (cp >> 6));
            buf[1] = static_cast<char>(0x80 | (cp & 0x3F));
            len = 2;
        } else if (cp < 0x10000) {
            buf[0] = static_cast<char>(0xE0 | (cp >> 12));
            buf[1] = static_cast<char>(0x80 | ((cp >> 6) & 0x3F));
            buf[2] = static_cast<char>(0x80 | (cp & 0x3F));
            len = 3;
        } else {
            buf[0] = static_cast<char>(0xF0 | (cp >> 18));
            buf[1] = static_cast<char>(0x80 | ((cp >> 12) & 0x3F));
            buf[2] = static_cast<char>(0x80 | ((cp >> 6) & 0x3F));
            buf[3] = static_cast<char>(0x80 | (cp & 0x3F));
            len = 4;
        }
        if (!out.append(buf, len)) return false;
    }
    return true;
}

bool ReadFileBytes(const wchar_t* path, size_t maxBytes, DynArray<uint8_t>& out, DWORD* error) {
    out.clear();
    auto fail = [error](DWORD code) {
        if (error) *error = code;
        return false;
    };
    UniqueKernelHandle file(::CreateFileW(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                                          nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr));
    if (!file) return fail(::GetLastError());
    LARGE_INTEGER size{};
    if (!::GetFileSizeEx(file.Get(), &size) || size.QuadPart < 0) return fail(::GetLastError());
    if (static_cast<unsigned long long>(size.QuadPart) > maxBytes) return fail(ERROR_FILE_TOO_LARGE);
    const size_t total = static_cast<size_t>(size.QuadPart);
    if (!out.resize(total)) return fail(ERROR_NOT_ENOUGH_MEMORY);
    size_t done = 0;
    while (done < total) {
        DWORD got = 0;
        const DWORD want = static_cast<DWORD>(total - done);
        if (!::ReadFile(file.Get(), out.data() + done, want, &got, nullptr)) return fail(::GetLastError());
        if (got == 0) break;
        done += got;
    }
    out.resize(done);
    if (error) *error = ERROR_SUCCESS;
    return true;
}

bool Document::Store(std::wstring_view s, uint32_t& off) {
    off = static_cast<uint32_t>(text_.size());
    return text_.append(s.data(), s.size()) && text_.push_back(L'\0');
}

Entry Document::At(size_t i) const noexcept {
    const RawEntry& r = entries_[i];
    const wchar_t* t = text_.data();
    return {{t + r.section, r.sectionLen}, {t + r.key, r.keyLen}, {t + r.value, r.valueLen}};
}

bool Document::Parse(std::span<const uint8_t> utf8, const ParseOptions& opt) {
    text_.reset();
    entries_.reset();
    sections_.reset();
    malformed_ = 0;
    if (utf8.size() > kMaxFileSize) return false;

    DynArray<wchar_t> src;
    if (!DecodeUtf8(utf8, src)) return false;
    std::wstring_view all(src.data() ? src.data() : L"", src.size());
    if (!all.empty() && all.front() == 0xFEFF) all.remove_prefix(1);

    DynArray<wchar_t> value;
    uint32_t secOff = 0;
    if (!Store(L"", secOff)) return false;
    uint32_t secLen = 0;
    bool literal = false;
    bool ignoreSection = false;

    while (!all.empty()) {
        size_t eol = all.find_first_of(L"\r\n");
        std::wstring_view line = all.substr(0, eol);
        if (eol == std::wstring_view::npos) {
            all = {};
        } else {
            size_t skip = (all[eol] == L'\r' && eol + 1 < all.size() && all[eol + 1] == L'\n') ? 2 : 1;
            all.remove_prefix(eol + skip);
        }

        line = Trim(line);
        if (line.empty() || line.front() == L';' || line.front() == L'#') continue;

        if (line.front() == L'[') {
            size_t close = line.find(L']');
            if (close == std::wstring_view::npos) {
                ++malformed_;
                ignoreSection = true;
                continue;
            }
            std::wstring_view name = Trim(line.substr(1, close - 1));
            if (!Store(name, secOff)) return false;
            secLen = static_cast<uint32_t>(name.size());
            sections_.push_back(secOff);
            sections_.push_back(secLen);
            literal = opt.literalSection != nullptr && EqualsI(name, opt.literalSection);
            ignoreSection = false;
            continue;
        }

        size_t eq = line.find(L'=');
        if (eq == std::wstring_view::npos || eq == 0) {
            ++malformed_;
            continue;
        }
        if (ignoreSection) continue;
        std::wstring_view key = Trim(line.substr(0, eq));
        std::wstring_view raw = line.substr(eq + 1);
        if (key.empty()) {
            ++malformed_;
            continue;
        }
        if (!literal) raw = StripInlineComment(raw);
        raw = Trim(raw);

        value.clear();
        for (size_t i = 0; i < raw.size(); ++i) {
            wchar_t c = raw[i];
            if (c == L'\\' && i + 1 < raw.size()) {
                wchar_t e = raw[i + 1];
                wchar_t r = 0;
                if (e == L'n') r = L'\n';
                else if (e == L't') r = L'\t';
                else if (e == L'\\') r = L'\\';
                else if (e == L';' || e == L'#') r = e;
                if (r != 0) {
                    value.push_back(r);
                    ++i;
                    continue;
                }
            }
            value.push_back(c);
        }

        RawEntry e{};
        e.section = secOff;
        e.sectionLen = secLen;
        e.keyLen = static_cast<uint32_t>(key.size());
        e.valueLen = static_cast<uint32_t>(value.size());
        // Out of memory: stop with the entries stored so far, which are all complete.
        if (!Store(key, e.key) || !Store({value.data() ? value.data() : L"", value.size()}, e.value) ||
            !entries_.push_back(e))
            return false;
    }
    return text_.size() > 0;
}

bool Document::Load(const wchar_t* path, const ParseOptions& opt, DWORD* error) {
    DynArray<uint8_t> bytes;
    if (!ReadFileBytes(path, kMaxFileSize, bytes, error)) return false;
    if (Parse(bytes.span(), opt)) return true;
    if (error) *error = ERROR_NOT_ENOUGH_MEMORY;
    return false;
}

const wchar_t* Document::Get(std::wstring_view section, std::wstring_view key) const noexcept {
    for (size_t i = entries_.size(); i-- > 0;) {
        Entry e = At(i);
        if (EqualsI(e.key, key) && EqualsI(e.section, section)) return text_.data() + entries_[i].value;
    }
    return nullptr;
}

bool Document::HasSection(std::wstring_view section) const noexcept {
    for (size_t i = 0; i + 1 < sections_.size(); i += 2) {
        if (EqualsI({text_.data() + sections_[i], sections_[i + 1]}, section)) return true;
    }
    return false;
}

void Writer::Raw(std::wstring_view s) {
    if (!EncodeUtf8(s, buf_)) ok_ = false;
}

void Writer::Comment(std::wstring_view text) {
    Raw(L"; ");
    Raw(text);
    Raw(L"\r\n");
}

void Writer::Section(std::wstring_view name) {
    Raw(L"[");
    Raw(name);
    Raw(L"]\r\n");
}

void Writer::Blank() { Raw(L"\r\n"); }

void Writer::Value(std::wstring_view key, std::wstring_view value) {
    Raw(key);
    Raw(L"=");
    size_t start = 0;
    for (size_t i = 0; i < value.size(); ++i) {
        const wchar_t* esc = nullptr;
        switch (value[i]) {
        case L'\\': esc = L"\\\\"; break;
        case L'\n': esc = L"\\n"; break;
        case L'\t': esc = L"\\t"; break;
        case L'\r': esc = L""; break;
        default: break;
        }
        if (esc) {
            Raw(value.substr(start, i - start));
            Raw(esc);
            start = i + 1;
        }
    }
    Raw(value.substr(start));
    Raw(L"\r\n");
}

bool Writer::WriteAtomic(const wchar_t* path) const {
    if (!ok_) return false;
    WBuf<1100> tmp(path);
    tmp.Append(L".tmp");
    if (tmp.size() != ::wcslen(path) + 4) return false;  // path too long
    {
        UniqueKernelHandle file(
            ::CreateFileW(tmp.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr));
        if (!file) return false;
        const char* p = buf_.data();
        size_t left = buf_.size();
        while (left > 0) {
            DWORD written = 0;
            DWORD chunk = left > 0x10000000 ? 0x10000000 : static_cast<DWORD>(left);
            if (!::WriteFile(file.Get(), p, chunk, &written, nullptr) || written == 0) {
                file.Reset();
                ::DeleteFileW(tmp.c_str());
                return false;
            }
            p += written;
            left -= written;
        }
        if (!::FlushFileBuffers(file.Get())) {
            file.Reset();
            ::DeleteFileW(tmp.c_str());
            return false;
        }
    }
    if (!::MoveFileExW(tmp.c_str(), path, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
        ::DeleteFileW(tmp.c_str());
        return false;
    }
    return true;
}

}  // namespace ini
