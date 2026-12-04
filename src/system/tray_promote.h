// Notification-area icon visibility on Windows 11 22H2 and later.
// Explorer keeps one subkey per icon under HKCU\Control Panel\NotifyIconSettings, with the program in ExecutablePath
// and IsPromoted (REG_DWORD): 1 = always shown next to the clock, 0 = hidden behind the ^ arrow. A new icon has no
// IsPromoted value until somebody chooses, and Explorer hides it. Explorer applies changes to IsPromoted at once.
// This is undocumented and may change with any Windows update: every function fails quietly.
// (C) 2026 Salvatore Meschini. MIT License.
#pragma once

#include <cstdint>

namespace traypromote {

enum class Result : uint8_t {
    Promoted,     // at least one icon was made visible
    Unchanged,    // the matching icons needed no change: nothing written
    NotFound,     // no matching icon (Explorer has not registered it yet)
    Unsupported,  // no NotifyIconSettings key: Windows 10, or Windows 11 before 22H2
    Error         // the registry could not be read or written; nothing was changed
};

// True when Windows keeps a visibility setting for each icon (Windows 11 22H2 and later).
bool IsSupported();

// Makes the icons registered by this executable visible, but only those nobody has chosen a visibility for yet (no
// IsPromoted value): an icon the user hid stays hidden. Unchanged means every icon of this executable already has a
// visibility set.
Result PromoteOwn();

// Makes every icon known to Explorer visible, including the ones the user hid on purpose. 'promoted' receives the
// number of icons changed (some may have been changed even when the result is Error). Unchanged means they were all
// visible already.
Result PromoteAll(unsigned& promoted);

}  // namespace traypromote
