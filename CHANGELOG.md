# Changelog

All notable changes to Awake are documented in this file.

## [1.1.0] - 2026-12-05

### Added

- **Active until** in the tray menu: keeps the PC awake until a date and time you choose, then goes back to the
  previous mode.
  - The submenu offers your last three times at their next occurrence ("Today, 18:00", "Tomorrow, 09:00").
  - *Choose date and time…* opens a small window. Pick today or any day in the next four weeks, then type the time
    as you like (`18:00`, `1800`, `18h30`, `6 pm`) or step it in quarter hours with the arrow keys. A summary
    says when Awake will stop and how long that is from now, before you press *Start*.
  - Shortcuts in the window pick the end of your scheduled active time or the start of the next one.
  - While it runs, the menu item shows the end time. Click the ticked time in the submenu to stop early.
  - The end time follows the wall clock, including daylight saving changes and manual clock changes. It carries
    on after a restart or sign-out as long as the time is still ahead.
- **Keep the PC on, but let the screen turn off**: a new keep-awake method in Settings > Keep awake. Awake asks
  Windows not to sleep, so downloads, backups and other programs keep running, but the screen turns off after
  its usual timeout.
- **Turn off the screen now** in the tray menu. It's shown only with the methods that don't press keys, because a
  key press would turn the screen straight back on.
- On first run on Windows 11 22H2 and later, the tray icon is shown next to the clock instead of in the overflow
  area, unless you have already hidden it.
- **Show all icons** in Settings > General: makes every notification area icon visible next to the clock, and says
  how many icons it changed.
- New settings file keys `ActiveUntil` and `RecentUntil` in `[KeepAwake]`, and the value `SystemOnly` for
  `Method`.
- All new text is translated into the 34 bundled languages.
- `CHANGELOG.md` (this file).

### Changed

- The tray menu has two new items: *Active until*, between *Active for* and *Inactive for*, and *Turn off the
  screen now*, shown with the methods that don't press keys.
- The README covers using Awake; building it and how it works moved to `DEVELOPMENT.md`.

### Fixed

- Awake now exits cleanly when it's asked to close (`WM_CLOSE`, for example from an installer or `taskkill`
  without `/F`). It used to keep running in the background with its
  window gone.
- Starting Awake while another Windows user's copy runs in the same session (Run as different user) now starts
  your own copy instead of opening the other user's Settings window.
- A settings file that was out of reach at startup (a profile or redirected folder that wasn't ready yet at
  sign-in) is no longer overwritten with the default settings.
- Settings no longer opens with an empty tab when a tab or the schedule grid can't be created; the next attempt
  starts afresh.
- Reading the settings file stops cleanly when memory runs out, instead of continuing with a partial result.
- The *Key to use* list on the Keep awake tab no longer measures an uninitialised buffer when an item is missing.

## [1.0.0] - 2026-12-03

First public release.

### Added

- A tray icon with a coloured LED: green while Awake keeps the PC awake, amber while it does so for a while or
  because of the weekly schedule, red when it isn't doing anything.
- Modes:
  - **Active** keeps the PC awake until you turn it off;
  - **Scheduled** follows a weekly schedule;
  - **Active for** keeps the PC awake for a set time;
  - **Inactive for** lets it sleep normally for a set time.
  When a timer runs out, Awake goes back to the previous mode.
- Keep-awake methods:
  - *Pretend I'm still using the PC* presses an unused key (F13 to F24, F15 by default), sends an invisible mouse
    nudge or sends a custom virtual-key code, only after a configurable idle time;
  - *Just keep the PC and screen on* uses a Windows power request;
  - *Both* combines the two.
- Optional pause while the PC is locked or running on battery. Unattended wake-ups are ignored, so a scheduled
  maintenance wake doesn't keep the PC on.
- The Settings window, with General, Keep awake, Pause, Durations and Schedule tabs:
  - **General**: language, theme and start at sign-in;
  - **Durations**: an editable list of up to 16 *Active for* and *Inactive for* times;
  - **Schedule**: a weekly planner with 48 half-hour slots per day, mouse and keyboard editing, and working days
    taken from the Windows region settings.
- Light and dark themes that follow Windows, high contrast support and per-monitor DPI awareness.
- 35 languages, chosen automatically from the Windows display languages, with right-to-left layout for Arabic,
  Hebrew, Persian and Urdu.
- A single portable executable with no installer and no service. Settings are stored in `%APPDATA%\Awake` or, in
  portable mode, in an `Awake.ini` next to the exe.
- Builds for x64 and ARM64 with MSVC, MinGW-w64 and the Intel compiler, with unit tests and a language file
  checker.

[Unreleased]: https://github.com/salvatoremeschini/awake/compare/v1.1.0...HEAD
[1.1.0]: https://github.com/salvatoremeschini/awake/compare/v1.0.0...v1.1.0
[1.0.0]: https://github.com/salvatoremeschini/awake/releases/tag/v1.0.0
