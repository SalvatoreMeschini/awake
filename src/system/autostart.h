// "Start Awake when I sign in": the HKCU Run entry is the single source of truth.
// (C) 2026 Salvatore Meschini. MIT License.
#pragma once

namespace autostart {

bool IsEnabled();
bool Enable(const wchar_t* exePath, bool enable);
// True when the user switched Awake off in Task Manager > Startup apps.
bool IsDisabledByUser();
// If the Run entry exists but points to another path (the exe was moved), update it.
void RepairPath(const wchar_t* exePath);

}  // namespace autostart
