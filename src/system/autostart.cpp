// Autostart registry entry.
// (C) 2026 Salvatore Meschini. MIT License.
#include "system/autostart.h"

#include "core/settings.h"
#include "util/handles.h"
#include "util/wstr.h"

namespace autostart {

namespace {

constexpr const wchar_t* kRunKey = L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";
constexpr const wchar_t* kApprovedKey = L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\StartupApproved\\Run";
constexpr const wchar_t* kValueName = L"Awake";

void BuildRunCommand(const wchar_t* exePath, WBuf<kMaxPath + 32>& out) {
    out.Assign(L"\"");
    out.Append(exePath);
    out.Append(L"\" --autostart");
}

bool ReadRunValue(wchar_t* out, DWORD cap) {
    DWORD type = 0, bytes = cap * sizeof(wchar_t);
    const LSTATUS st = ::RegGetValueW(HKEY_CURRENT_USER, kRunKey, kValueName,
                                      RRF_RT_REG_SZ | RRF_RT_REG_EXPAND_SZ | RRF_NOEXPAND, &type, out, &bytes);
    return st == ERROR_SUCCESS;
}

}  // namespace

bool IsEnabled() {
    wchar_t buf[kMaxPath + 32];
    return ReadRunValue(buf, static_cast<DWORD>(std::size(buf)));
}

bool Enable(const wchar_t* exePath, bool enable) {
    UniqueKey key;
    if (::RegCreateKeyExW(HKEY_CURRENT_USER, kRunKey, 0, nullptr, 0, KEY_SET_VALUE | KEY_QUERY_VALUE, nullptr,
                          key.Put(), nullptr) != ERROR_SUCCESS)
        return false;
    if (!enable) {
        const LSTATUS st = ::RegDeleteValueW(key.Get(), kValueName);
        return st == ERROR_SUCCESS || st == ERROR_FILE_NOT_FOUND;
    }
    WBuf<kMaxPath + 32> cmd;
    BuildRunCommand(exePath, cmd);
    return ::RegSetValueExW(key.Get(), kValueName, 0, REG_SZ, reinterpret_cast<const BYTE*>(cmd.c_str()),
                            static_cast<DWORD>((cmd.size() + 1) * sizeof(wchar_t))) == ERROR_SUCCESS;
}

bool IsDisabledByUser() {
    BYTE data[16] = {};
    DWORD bytes = sizeof(data);
    if (::RegGetValueW(HKEY_CURRENT_USER, kApprovedKey, kValueName, RRF_RT_REG_BINARY, nullptr, data, &bytes) !=
            ERROR_SUCCESS ||
        bytes == 0)
        return false;
    // Task Manager writes 02/06 for enabled and 03/07 for disabled in the first byte.
    return (data[0] & 1) != 0;
}

void RepairPath(const wchar_t* exePath) {
    wchar_t current[kMaxPath + 32];
    if (!ReadRunValue(current, static_cast<DWORD>(std::size(current)))) return;
    WBuf<kMaxPath + 32> want;
    BuildRunCommand(exePath, want);
    if (EqualsI(current, want.view())) return;
    // Only follow the exe when the registered one is gone (it was moved). Starting another copy, such as a test
    // build or a copy in Downloads, must not take over the user's startup entry.
    std::wstring_view cmd(current);
    std::wstring_view registered;
    if (!cmd.empty() && cmd.front() == L'"') {
        const size_t close = cmd.find(L'"', 1);
        registered = close == std::wstring_view::npos ? cmd.substr(1) : cmd.substr(1, close - 1);
    } else {
        registered = cmd.substr(0, cmd.find(L' '));
    }
    WBuf<kMaxPath> path(registered);
    const DWORD attr = ::GetFileAttributesW(path.c_str());
    if (attr == INVALID_FILE_ATTRIBUTES || (attr & FILE_ATTRIBUTE_DIRECTORY)) Enable(exePath, true);
}

}  // namespace autostart
