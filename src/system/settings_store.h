// Where the settings file lives (portable or %APPDATA%) and how it is written (atomically).
// (C) 2026 Salvatore Meschini. MIT License.
#pragma once

#include "core/settings.h"
#include "util/wstr.h"

class SettingsStore {
public:
    enum class LoadResult { Loaded, Missing, Unreadable };

    // Portable mode when Awake.ini exists next to the exe; otherwise %APPDATA%\Awake\Awake.ini.
    // A portable file that cannot be written (read-only media, folder or file) is still read, but the settings are
    // saved to %APPDATA% from then on, and that copy is preferred on later starts.
    void Init(const wchar_t* exeDir);
    // Missing = no settings file (first run). Unreadable = the file exists but could not be read even after a few
    // retries (locked by a sync tool, I/O error, too large); saving is then disabled for the session so the
    // user's file is never overwritten with defaults.
    LoadResult Load(Settings& s);
    // Writes atomically. In portable mode a failed write falls back to %APPDATA%.
    // After a Missing load, a file that has appeared since (the profile folder was not reachable yet at sign-in) is
    // never replaced: saving is disabled for the session instead, as for an Unreadable file.
    bool Save(const Settings& s);
    const wchar_t* Path() const { return path_.c_str(); }
    bool Portable() const { return portable_; }

private:
    bool AppDataPath(WBuf<kMaxPath>& out, bool create) const;
    WBuf<kMaxPath> path_;      // where settings are written
    WBuf<kMaxPath> readPath_;  // where they are read from (differs only for a read-only portable file)
    bool portable_ = false;
    bool readOnly_ = false;
    bool missingAtLoad_ = false;  // Load found no file and nothing has been written since
};
