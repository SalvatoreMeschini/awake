// Settings file location and atomic writes.
// (C) 2026 Salvatore Meschini. MIT License.
#include "system/settings_store.h"

#include "core/ini.h"

#include <shlobj.h>

bool SettingsStore::AppDataPath(WBuf<kMaxPath>& out, bool create) const {
    PWSTR folder = nullptr;
    if (FAILED(::SHGetKnownFolderPath(FOLDERID_RoamingAppData, KF_FLAG_DEFAULT, nullptr, &folder)) || !folder) {
        if (folder) ::CoTaskMemFree(folder);
        return false;
    }
    out.Assign(folder);
    ::CoTaskMemFree(folder);
    out.Append(L"\\Awake");
    if (create && !::CreateDirectoryW(out.c_str(), nullptr) && ::GetLastError() != ERROR_ALREADY_EXISTS) return false;
    out.Append(L"\\Awake.ini");
    return out.size() + 1 < kMaxPath;
}

namespace {

bool FileExists(const wchar_t* path) {
    const DWORD attr = ::GetFileAttributesW(path);
    return attr != INVALID_FILE_ATTRIBUTES && !(attr & FILE_ATTRIBUTE_DIRECTORY);
}

// Can Awake replace this file? (The atomic save writes "<file>.tmp" next to it and renames it over the file.)
bool CanReplace(const wchar_t* path) {
    const DWORD attr = ::GetFileAttributesW(path);
    if (attr == INVALID_FILE_ATTRIBUTES || (attr & FILE_ATTRIBUTE_READONLY)) return false;
    WBuf<kMaxPath + 8> probe(path);
    probe.Append(L".tmp");
    // DELETE access is required by FILE_FLAG_DELETE_ON_CLOSE.
    HANDLE h = ::CreateFileW(probe.c_str(), GENERIC_WRITE | DELETE, 0, nullptr, CREATE_NEW,
                             FILE_ATTRIBUTE_TEMPORARY | FILE_FLAG_DELETE_ON_CLOSE, nullptr);
    if (h == INVALID_HANDLE_VALUE) return ::GetLastError() == ERROR_FILE_EXISTS;  // a leftover .tmp: writable
    ::CloseHandle(h);
    return true;
}

}  // namespace

void SettingsStore::Init(const wchar_t* exeDir) {
    WBuf<kMaxPath> portable(exeDir);
    portable.Append(L"\\Awake.ini");
    WBuf<kMaxPath> appData;
    const bool haveAppData = AppDataPath(appData, false);
    if (FileExists(portable.c_str())) {
        if (CanReplace(portable.c_str())) {
            path_ = readPath_ = portable;
            portable_ = true;
            return;
        }
        // Read-only portable copy: keep reading it until a profile copy exists, but write to the profile.
        portable_ = false;
        path_ = haveAppData ? appData : portable;
        readPath_ = (haveAppData && FileExists(appData.c_str())) ? appData : portable;
        return;
    }
    portable_ = false;
    path_ = readPath_ = haveAppData ? appData : portable;  // no profile folder: last resort next to the exe
}

SettingsStore::LoadResult SettingsStore::Load(Settings& s) {
    DWORD error = ERROR_SUCCESS;
    for (int attempt = 0; attempt < 5; ++attempt) {
        ini::Document doc;
        // Inline ';' comments are allowed in every section of the settings file.
        if (doc.Load(readPath_.c_str(), {nullptr}, &error)) {
            ReadSettings(doc, s);
            return LoadResult::Loaded;
        }
        if (error == ERROR_FILE_NOT_FOUND || error == ERROR_PATH_NOT_FOUND) {
            missingAtLoad_ = true;
            return LoadResult::Missing;
        }
        if (error != ERROR_SHARING_VIOLATION && error != ERROR_LOCK_VIOLATION) break;
        ::Sleep(100);  // briefly locked by a sync or backup tool: try again
    }
    readOnly_ = true;
    return LoadResult::Unreadable;
}

bool SettingsStore::Save(const Settings& s) {
    if (readOnly_) return false;
    // Nothing was found at load time, so the settings in memory started from the defaults. A file that exists now was
    // out of reach then (a profile or redirected folder not ready yet at sign-in): keep it rather than replace it.
    auto unseen = [this](const wchar_t* path) {
        if (!missingAtLoad_ || !FileExists(path)) return false;
        readOnly_ = true;
        return true;
    };
    ini::Writer w;
    WriteSettings(s, w);
    if (!portable_) {
        WBuf<kMaxPath> p;
        if (AppDataPath(p, true)) path_ = p;
    }
    if (unseen(path_.c_str())) return false;
    if (w.WriteAtomic(path_.c_str())) {
        readPath_ = path_;
        missingAtLoad_ = false;
        return true;
    }
    if (portable_) {
        // Read-only media or folder: fall back to the profile.
        WBuf<kMaxPath> p;
        if (AppDataPath(p, true)) {
            if (unseen(p.c_str())) return false;
            if (w.WriteAtomic(p.c_str())) {
                path_ = readPath_ = p;
                portable_ = false;
                missingAtLoad_ = false;
                return true;
            }
        }
    }
    return false;
}
