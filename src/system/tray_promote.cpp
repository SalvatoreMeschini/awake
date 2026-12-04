// Notification-area icon visibility.
// (C) 2026 Salvatore Meschini. MIT License.
#include "system/tray_promote.h"

#include "core/settings.h"
#include "util/dynarray.h"
#include "util/handles.h"
#include "util/wstr.h"

#include <objbase.h>
#include <shlobj.h>

namespace traypromote {

namespace {

constexpr const wchar_t* kIconsKey = L"Control Panel\\NotifyIconSettings";
constexpr const wchar_t* kPathValue = L"ExecutablePath";
constexpr const wchar_t* kPromotedValue = L"IsPromoted";

using PathBuf = WBuf<kMaxPath>;

// Removes the "\\?\" prefix ("\\?\UNC\server\share" becomes "\\server\share").
void StripLongPrefix(PathBuf& path) {
    const std::wstring_view p = path.view();
    if (p.starts_with(L"\\\\?\\UNC\\")) {
        const PathBuf rest(p.substr(8));
        path.Assign(L"\\\\").Append(rest);
    } else if (p.starts_with(L"\\\\?\\")) {
        const PathBuf rest(p.substr(4));
        path = rest;
    }
}

// Every spelling of this executable's path that Explorer may have stored.
struct Candidates {
    PathBuf path[3];
    int count = 0;

    void Add(PathBuf p) {
        StripLongPrefix(p);
        if (p.empty() || count == static_cast<int>(std::size(path))) return;
        for (int i = 0; i < count; ++i)
            if (EqualsI(path[i], p)) return;
        path[count++] = p;
    }
    bool Matches(std::wstring_view full) const {
        for (int i = 0; i < count; ++i)
            if (EqualsI(path[i], full)) return true;
        return false;
    }
};

bool OwnCandidates(Candidates& c) {
    const DWORD cap = static_cast<DWORD>(PathBuf::capacity());
    PathBuf module;
    const DWORD n = ::GetModuleFileNameW(nullptr, module.data(), cap);
    if (n == 0 || n >= cap) return false;
    module.SyncLength();
    c.Add(module);
    // The long form of an 8.3 path.
    PathBuf longPath;
    const DWORD l = ::GetLongPathNameW(module.c_str(), longPath.data(), cap);
    if (l > 0 && l < cap) {
        longPath.SyncLength();
        c.Add(longPath);
    }
    // The path as other processes (Explorer included) see it; it can differ, for example on a SUBST drive.
    PathBuf image;
    DWORD size = cap;
    if (::QueryFullProcessImageNameW(::GetCurrentProcess(), 0, image.data(), &size)) {
        image.SyncLength();
        c.Add(image);
    }
    return c.count > 0;
}

// Explorer stores ExecutablePath either as a plain path or as a known folder GUID followed by the rest of the path,
// such as "{6D809377-6AF0-444B-8957-A3773F02200E}\Awake\Awake.exe" for C:\Program Files\Awake\Awake.exe.
bool SameExecutable(std::wstring_view stored, const Candidates& own) {
    if (stored.empty()) return false;
    if (stored.front() != L'{') {
        PathBuf plain(stored);  // ReadPath limits it to the same size, so nothing is cut
        StripLongPrefix(plain);
        return own.Matches(plain);
    }
    constexpr size_t kGuidLen = 38;  // "{" + 36 characters + "}"
    if (stored.size() < kGuidLen + 2 || stored[kGuidLen - 1] != L'}' || stored[kGuidLen] != L'\\') return false;
    const std::wstring_view tail = stored.substr(kGuidLen);  // "\Awake\Awake.exe"
    wchar_t guidText[kGuidLen + 1];
    CopyStr(guidText, std::size(guidText), stored.substr(0, kGuidLen));
    GUID folder{};
    PathBuf base;
    if (::IIDFromString(guidText, &folder) == S_OK) {
        PWSTR known = nullptr;
        if (SUCCEEDED(::SHGetKnownFolderPath(folder, KF_FLAG_DEFAULT, nullptr, &known)) && known) base.Assign(known);
        ::CoTaskMemFree(known);  // required even when the call fails
    }
    if (!base.empty()) {
        std::wstring_view b = base.view();
        while (!b.empty() && b.back() == L'\\') b.remove_suffix(1);
        PathBuf full(b);
        full.Append(tail);
        return full.size() == b.size() + tail.size() && own.Matches(full);  // not truncated
    }
    // The folder could not be resolved: compare the rest of the path, which starts at a separator.
    for (int i = 0; i < own.count; ++i) {
        const std::wstring_view p = own.path[i].view();
        if (p.size() > tail.size() && EqualsI(p.substr(p.size() - tail.size()), tail)) return true;
    }
    return false;
}

bool ReadPath(HKEY key, PathBuf& out) {
    // RRF_RT_REG_SZ without RRF_NOEXPAND also accepts REG_EXPAND_SZ, expanded.
    DWORD bytes = static_cast<DWORD>(PathBuf::capacity() * sizeof(wchar_t));
    if (::RegGetValueW(key, nullptr, kPathValue, RRF_RT_REG_SZ, nullptr, out.data(), &bytes) != ERROR_SUCCESS) {
        out.Clear();  // missing, or too long to be this executable
        return false;
    }
    out.SyncLength();
    return true;
}

enum class Visibility : uint8_t { Unset, Shown, Hidden };

Visibility ReadVisibility(HKEY key) {
    DWORD type = 0, value = 0, bytes = sizeof(value);
    const LSTATUS st = ::RegQueryValueExW(key, kPromotedValue, nullptr, &type, reinterpret_cast<BYTE*>(&value), &bytes);
    if (st == ERROR_FILE_NOT_FOUND) return Visibility::Unset;
    // Anything unexpected counts as a choice already made: PromoteOwn leaves it alone.
    return st == ERROR_SUCCESS && type == REG_DWORD && bytes == sizeof(value) && value == 1 ? Visibility::Shown
                                                                                            : Visibility::Hidden;
}

struct KeyName {
    wchar_t text[256];  // registry key names are at most 255 characters
};

bool ListSubkeys(HKEY root, DynArray<KeyName>& out) {
    for (DWORD i = 0;; ++i) {
        KeyName k{};
        DWORD len = static_cast<DWORD>(std::size(k.text));
        const LSTATUS st = ::RegEnumKeyExW(root, i, k.text, &len, nullptr, nullptr, nullptr, nullptr);
        if (st == ERROR_NO_MORE_ITEMS) return true;
        if (st != ERROR_SUCCESS || !out.push_back(k)) return false;
    }
}

// Sets IsPromoted = 1 on the icons of 'own', or on every icon when 'own' is nullptr. For 'own' only icons without an
// IsPromoted value change; otherwise every icon that is not visible does. Visible icons are never written.
Result Promote(const Candidates* own, unsigned& promoted) {
    promoted = 0;
    UniqueKey root;
    const LSTATUS st = ::RegOpenKeyExW(HKEY_CURRENT_USER, kIconsKey, 0, KEY_READ, root.Put());
    if (st == ERROR_FILE_NOT_FOUND) return Result::Unsupported;
    if (st != ERROR_SUCCESS) return Result::Error;

    // Take the names first: Explorer may add or remove icons meanwhile, which would shift the enumeration.
    DynArray<KeyName> names;
    bool failed = !ListSubkeys(root.Get(), names);  // carry on with what was listed
    unsigned matched = 0;
    for (const KeyName& name : names) {
        Visibility vis = Visibility::Hidden;
        {
            UniqueKey icon;
            if (::RegOpenKeyExW(root.Get(), name.text, 0, KEY_QUERY_VALUE, icon.Put()) != ERROR_SUCCESS)
                continue;  // removed by Explorer in the meantime
            if (own) {
                PathBuf path;
                if (!ReadPath(icon.Get(), path) || !SameExecutable(path.view(), *own)) continue;
            }
            vis = ReadVisibility(icon.Get());
        }
        ++matched;
        if (own ? vis != Visibility::Unset : vis == Visibility::Shown) continue;
        // Write access only for the icons that change.
        UniqueKey icon;
        const DWORD one = 1;
        if (::RegOpenKeyExW(root.Get(), name.text, 0, KEY_SET_VALUE, icon.Put()) == ERROR_SUCCESS &&
            ::RegSetValueExW(icon.Get(), kPromotedValue, 0, REG_DWORD, reinterpret_cast<const BYTE*>(&one),
                             sizeof(one)) == ERROR_SUCCESS)
            ++promoted;
        else failed = true;
    }
    if (promoted > 0) return Result::Promoted;
    if (failed) return Result::Error;
    return matched > 0 ? Result::Unchanged : Result::NotFound;
}

}  // namespace

bool IsSupported() {
    UniqueKey root;
    return ::RegOpenKeyExW(HKEY_CURRENT_USER, kIconsKey, 0, KEY_READ, root.Put()) == ERROR_SUCCESS;
}

Result PromoteOwn() {
    Candidates own;
    if (!OwnCandidates(own)) return Result::Error;
    unsigned promoted = 0;
    return Promote(&own, promoted);
}

Result PromoteAll(unsigned& promoted) { return Promote(nullptr, promoted); }

}  // namespace traypromote
