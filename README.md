# Awake

Sound familiar?

- You stop typing for five minutes to read a long document or take a phone call, and Teams turns you yellow
  and tells everyone you're **Away**.
- You start a big download, a backup or a long build, come back an hour later and find the PC went to sleep
  halfway through.
- You're giving a presentation, following a video tutorial or watching a log scroll by, and the screen keeps
  going dark.
- You connect to your office PC from home, only to find it asleep. (Awake can't wake a PC that's already
  asleep, so leave it Active or Scheduled on the office PC before you head home, and keep *Pause while the PC
  is locked* turned off.)
- You changed the power settings "just for today" and forgot to change them back.
- You want the PC to stay awake during working hours but sleep at night and over the weekend.

Awake sorts all of this out with one click, and undoes it just as easily.

Awake is a small Windows tray app that keeps your PC awake. While it's on, the PC won't go to sleep, the
screen stays on, and chat apps such as Teams keep showing you as available. When you're done, one click turns
it off and Windows goes back to normal.

It's a single portable `.exe`: no installer, no runtime to install, no background service. It uses practically
no CPU and very little memory, and it speaks 35 languages.

![The tray menu, with the Active for submenu open (dark theme)](docs/tray-menu.png) ![The tray menu, with the Active for submenu open (light theme)](docs/tray-menu-light.png)

## Features

- A coloured LED in the notification area tells you what's going on at a glance:
  - **green**: Awake is keeping the PC awake;
  - **amber**: it's keeping the PC awake for a while, or because your weekly schedule says so;
  - **red**: it isn't doing anything right now.
- Keep the PC awake until you say otherwise (**Active**), for a set time (**Active for**), or on a weekly schedule. You can
  also let it sleep normally for a while (**Inactive for**). When a timer runs out, Awake goes back to whatever
  it was doing before.
- You choose the times offered by **Active for** and **Inactive for**.
- Two ways to keep the PC awake, or both together (see [Settings](#settings)).
- Optionally pauses while the PC is locked or running on battery.
- Light and dark mode that follow Windows, high contrast support, and sharp text at any display scaling.
- 35 languages: English, Arabic, Bengali, Chinese (Simplified and Traditional), Czech, Danish, Dutch, Finnish,
  French, German, Greek, Hebrew, Hindi, Hungarian, Indonesian, Italian, Japanese, Korean, Malay, Norwegian
  (Bokmål), Persian, Polish, Portuguese (Brazil and Portugal), Romanian, Russian, Spanish (Spain and Latin
  America), Swedish, Thai, Turkish, Ukrainian, Urdu and Vietnamese.
- Portable mode: put an `Awake.ini` file next to the exe and your settings travel with it.
- Runs on Windows 10 1809 or later and Windows 11, on x64 and ARM64 PCs.

## Getting started

Awake lives at [github.com/salvatoremeschini/awake](https://github.com/salvatoremeschini/awake). Download the
latest version from the [Releases page](https://github.com/salvatoremeschini/awake/releases). There are
four zips that all work the same way:

| Zip | For |
|---|---|
| [`Awake-mingw-x64.zip`](https://github.com/salvatoremeschini/awake/releases/latest/download/Awake-mingw-x64.zip) | Most PCs (Intel or AMD, 64-bit). Pick this one if you're not sure. |
| [`Awake-msvc-x64.zip`](https://github.com/salvatoremeschini/awake/releases/latest/download/Awake-msvc-x64.zip) | Intel or AMD, 64-bit, built with Visual Studio (MSVC) |
| [`Awake-msvc-arm64.zip`](https://github.com/salvatoremeschini/awake/releases/latest/download/Awake-msvc-arm64.zip) | ARM PCs (Snapdragon, Windows on ARM) |
| [`Awake-intel-x64.zip`](https://github.com/salvatoremeschini/awake/releases/latest/download/Awake-intel-x64.zip) | Intel or AMD, 64-bit, built with Intel oneAPI |

Unzip it anywhere: there's nothing to install. Then run `Awake.exe`. No window opens; look for the LED in the notification area instead. Windows 11 puts new icons
in the overflow area (behind the `^` arrow), so on Windows 11 22H2 or later Awake moves its LED next to the clock
the first time it runs from a folder. It does this only once: if you hide the LED again, for example in Windows
Settings > Personalization > Taskbar > Other system tray icons, Awake leaves it hidden. The first time you run it,
Awake also shows a short notification to help you find it.

Click the LED with either mouse button (or select it with the keyboard and press Enter) to open the menu:

| Menu item | What it does |
|---|---|
| Active | Keeps the PC awake until you turn it off. Click it again to turn Awake off. |
| Scheduled > Follow weekly schedule | Keeps the PC awake only at the times marked in your weekly schedule. |
| Scheduled > Edit schedule... | Opens Settings on the Schedule tab. |
| Active for | Keeps the PC awake for the time you pick, then goes back to the previous mode. |
| Inactive for | Lets the PC sleep normally for the time you pick, then goes back to the previous mode. |
| Settings... | Opens the Settings window. |
| About Awake | Shows the version and build details. |
| Exit | Closes Awake. Windows goes back to its normal power settings. |

Clicking the item that's already ticked turns it off (or cancels a running timer). Hover over the LED to see
what Awake is doing, for example "Awake: Active, 1 h 12 min left".

If you start `Awake.exe` while it's already running, it simply opens Settings in the copy that's running.

Command-line options:

- `--settings` opens the Settings window once Awake has started.
- `--autostart` is what the "Start Awake when I sign in" entry uses. It skips the first-run notification, and if
  Awake is already running, this second copy just exits instead of opening Settings.

## Settings

The Settings window has a tab for each group of options down the left-hand side. Press Ctrl+Tab and
Ctrl+Shift+Tab to move between tabs. **Save** applies everything straight away, with no need to restart; **Cancel**,
Esc or closing the window throws your changes away.

![The General tab, with the list of languages open (dark theme)](docs/settings-languages.png)

![The General tab, with the list of languages open (light theme)](docs/settings-languages-light.png)

**General**

- *Language*: every language in the `languages` folder next to the exe, each shown in its own language.
  English is built in, so it's always there.
- *Theme*: System default, Light or Dark.
- *Start Awake when I sign in to Windows*: adds Awake to (or removes it from) your startup apps. If you've turned
  it off in Task Manager, Settings tells you so rather than quietly overriding your choice.
- *Notification area icons*: **Show all icons** makes every icon in the notification area visible next to the
  clock, not just Awake's, including the ones you hid on purpose. It works straight away (Save and Cancel don't
  affect it), and the line under the button says how many icons it changed. There's no undo: hide an icon again in
  Windows Settings > Personalization > Taskbar > Other system tray icons. Apps you install or update later can
  still start hidden. The row is shown on Windows 11 22H2 and later only.

**Keep awake**

- *Pretend I'm still using the PC* (the default): every so often, while you're not touching the keyboard or mouse,
  Awake presses a key that no program uses. Windows and apps such as Teams think you're still there, so there's no
  sleep, no screen saver and no "Away" status. It never does this while you're typing or moving the mouse.
- *Just keep the PC and screen on*: Awake asks Windows not to sleep or turn the screen off, without pressing any
  keys. The screen saver, the automatic lock and the "Away" status in chat apps can still kick in. You can see
  the request by running `powercfg /requests` in an administrator command prompt.
- *Both (strongest)*: uses both methods at once.
- *Key to use*: F13 to F24 (F15 is the default), an invisible mouse nudge that doesn't move the pointer, or a
  custom virtual-key code in hexadecimal. Keys that could cause trouble (mouse buttons, Windows, Alt, Shift, Ctrl,
  the Menu key, the lock keys, Print Screen, Pause, Sleep, the IME keys, and the media, volume, browser and app
  launch keys) aren't accepted.
- *Press and release the key fully*: normally Awake only sends the "key released" signal, which programs ignore.
  Only turn this on if your PC still goes to sleep.
- *Act after I've been idle for*: how many seconds without keyboard or mouse input before Awake steps in
  (10 to 590, 50 by default). The shortest sleep and screen timeouts Windows offers are one minute.

**Pause**

- *Pause while the PC is locked*: lets the PC sleep as usual while it's locked.
- *Only when plugged in*: Awake does nothing while the PC is running on battery. On PCs without a battery the
  option is greyed out.

**Durations**

The times listed in the **Active for** and **Inactive for** menus. Each one is a row with an hours box and a
minutes box:

- to change a time, type a new number or use the arrows next to it;
- to remove one, click the bin at the end of its row;
- to add one, click **Add a duration**, then type the hours and minutes in the new row;
- **Restore defaults** brings back the original list (5, 15, 30 and 45 minutes, and 1, 2, 4, 6, 8, 12 and
  24 hours).

You can have up to 16 times, each between 1 minute and 99 hours 59 minutes. Typing 90 minutes is fine: it becomes
1 hour 30 minutes. The list is sorted and any duplicates are removed when you save.

**Schedule**

![The weekly planner on the Schedule tab (dark theme)](docs/weekly-planner.png)

![The weekly planner on the Schedule tab (light theme)](docs/weekly-planner-light.png)

A weekly planner, 7 days by 48 half-hour slots. Click or drag to mark the times when Awake should keep the PC
awake. Dragging from a marked slot, or with the right mouse button, clears slots. Click a day's name to fill or
clear the whole day, click an hour to toggle that hour on every day, and right-click a day to copy it to the
working days or to every day, or to clear it. The buttons underneath offer a working week (9:00 to 17:00 on each
working day), every day round the clock, or a clean slate, and next to them Awake shows how many hours a week are
marked. The keyboard works too: the arrow keys move around, Shift and an arrow key select, Space toggles, and Home
and End jump to the start or end of the day.

The working days follow the *Country or region* set in Windows: Sunday to Thursday in Israel, Saudi Arabia, Egypt,
Bangladesh and most of the Arab world, Saturday to Thursday in Iran, Saturday to Wednesday in Afghanistan, and
Monday to Friday everywhere else. The same days make up the schedule Awake starts with. The button shows which days
and hours it fills, in your own language and time format.

Turn on *Follow this schedule* at the top to switch Awake to Scheduled mode when you save.

### Where your settings live

If there's a file called `Awake.ini` next to `Awake.exe`, Awake uses it (that's portable mode). To make a
portable copy, just create an empty `Awake.ini` there. Otherwise your settings are kept in
`%APPDATA%\Awake\Awake.ini`. It's a plain UTF-8 text file; if you edit it by hand and get something wrong, Awake
falls back to the default value instead of refusing to start.

### What's in Awake.ini

Settings saves everything at once, so you rarely need to touch the file. If you do, close Awake first: it rewrites
the whole file when it saves, which also drops any comments you added. A value Awake doesn't understand keeps its
default, and unknown keys are ignored. Switches take `1` or `0` (`true`/`false`, `yes`/`no` and `on`/`off` work
too), and anything after a `;` is a comment.

```ini
[General]
Language=it
Theme=System

[KeepAwake]
Mode=Scheduled
Method=Input
Key=F15
IdleSeconds=50
Durations=0:15,0:30,1:00,2:00

[Schedule]
WorkDays=Sun,Mon,Tue,Wed,Thu
Mon=09:00-17:00
Tue=09:00-17:00
Wed=08:30-12:00,13:00-17:30
Thu=09:00-17:00
Fri=
Sat=
Sun=09:00-17:00
```

| Section | Key | What it holds | Default |
|---|---|---|---|
| `[Awake]` | `FirstRunDone` | `1` once the first-run notification has been shown. | `0` |
| | `SchemaVersion` | The file format version, written by Awake for future use. | `1` |
| `[General]` | `Language` | The name of a file in the `languages` folder without `.ini` (`it`, `pt-BR`); `en` is built in. | Picked from your Windows display languages |
| | `Theme` | `System`, `Light` or `Dark`. | `System` |
| `[KeepAwake]` | `Mode` | `Off`, `Active` or `Scheduled`. The *Active for* and *Inactive for* timers are never saved. | `Active` |
| | `Method` | `Input` (*Pretend I'm still using the PC*), `PowerRequest` (*Just keep the PC and screen on*) or `Both`. | `Input` |
| | `Key` | `F13` to `F24`, `MouseNudge`, or a virtual-key code in hexadecimal such as `0x7E`. Keys that could cause trouble are refused. | `F15` |
| | `FullKeyPress` | `1` sends a full key press instead of only the key release. | `0` |
| | `IdleSeconds` | Seconds of inactivity before Awake steps in, `10` to `590`. | `50` |
| | `PauseWhenLocked` | `1` lets the PC sleep while it's locked. | `0` |
| | `OnlyOnAC` | `1` makes Awake do nothing on battery. | `0` |
| | `Durations` | The *Active for* and *Inactive for* times as `hours:minutes`, separated by commas: up to 16, from `0:01` to `99:59`. Written only when it differs from the defaults. | 5, 15, 30, 45 min, 1, 2, 4, 6, 8, 12, 24 h |
| `[Schedule]` | `WorkDays` | The days that make up the working week, from `Mon`, `Tue`, `Wed`, `Thu`, `Fri`, `Sat`, `Sun`. The Work week button, *Copy to working days* and a new schedule use them. Written only when set. | From your Windows *Country or region* |
| | `Mon` ... `Sun` | The marked times as `HH:MM-HH:MM` ranges separated by commas, on half hours (`24:00` is a valid end). Empty means nothing marked. When the section has any day keys, a missing day counts as empty. | 09:00-17:00 on working days |
| `[Windows]` | `SettingsPos` | Where the Settings window was last closed: `x,y,width,height` in screen pixels. | Centred on the monitor with the mouse pointer |

## Building from source

### Requirements

- Windows 10 or 11, and the Windows SDK 10.0.17763 (Windows 10 1809) or later: Awake targets 1809
  (`NTDDI_VERSION=0x0A000006`).
- A C++20 compiler. The code uses `std::span`, defaulted comparison operators and `std::wstring_view::starts_with`,
  and is built without exceptions or RTTI.
- PowerShell 5.1, which comes with Windows, for `build.cmd`.
- At least one of these toolchains:

| Toolchain | Minimum | Tested with |
|---|---|---|
| MSVC through `build.cmd` | Visual Studio 2022 (17.0) with the "Desktop development with C++" workload; for ARM64, also the ARM64 build tools | Visual Studio 2026, MSVC 14.52 |
| MSVC in the IDE (`Awake.slnx`) | Visual Studio 2026. Visual Studio 2022 17.14 or later also opens `.slnx` files, but the project uses the v145 toolset, so retarget it to v143 first | Visual Studio 2026 |
| MinGW-w64 GCC, x64 | GCC 10. MSYS2 UCRT64: `pacman -S mingw-w64-ucrt-x86_64-gcc` | GCC 16.2 (MSYS2 UCRT64) |
| Intel oneAPI DPC++/C++ (`icx`), x64 | A release that accepts `/std:c++20`. It uses Visual Studio's linker and the Windows SDK, so you need those too | oneAPI 2026.1 |

The minimums are the first versions with the C++20 features Awake uses; only the versions in the last column are
built regularly. ARM64 builds need MSVC: MinGW and Intel build x64 only, and Clang-based MinGW toolchains (such as
llvm-mingw or MSYS2 CLANG64) aren't supported.

### Building

Everything goes through `build.cmd`, a thin wrapper around `build.ps1` (Windows PowerShell 5.1 is all it needs):

```
build.cmd [msvc|mingw|intel|all] [x64|arm64] [release|debug|asan] [build|clean|test|analyze|rebuild]
```

The defaults are `msvc x64 release build`. A few examples:

```
build.cmd                     :: MSVC, x64, release
build.cmd mingw               :: MinGW-w64, x64, release
build.cmd intel               :: Intel oneAPI, x64, release
build.cmd msvc arm64          :: MSVC cross-compile for ARM64
build.cmd all                 :: every toolchain and architecture that's installed (ARM64 with MSVC only)
build.cmd test                :: build, then run the unit tests and the language file checker
build.cmd msvc analyze        :: MSVC code analysis (/analyze); fails on any warning
build.cmd msvc debug          :: debug build with the CRT leak checker
build.cmd msvc asan           :: AddressSanitizer build
```

The script finds Visual Studio with `vswhere`. It finds MinGW-w64 GCC on the `PATH` or in the usual MSYS2
folders. For Intel oneAPI it uses the compiler's own `compiler\latest\env\vars.bat` (or `setvars.bat`) from the
folder in `AWAKE_ONEAPI_ROOT` or `ONEAPI_ROOT`, then in the standard install folders under `Program Files`, then
in a few other folders where oneAPI is commonly unpacked on drives C:, D: and E:. If yours is somewhere else, set
`AWAKE_ONEAPI_ROOT`. With `all`, any toolchain that isn't installed is skipped with a warning. `analyze` and `asan`
are MSVC only, and ARM64 tests are built but only run on an ARM64 PC.

Builds are incremental. Intermediate files go to `build\<toolchain>-<arch>-<config>\`, and release builds are
copied to `dist\<toolchain>-<arch>\` along with the `languages` folder, `LICENSE`, this README with its screenshots
(in `docs\`) and `languages\langcheck.exe`, the language file checker for translators. When it's done, the script
prints a table with the result, exe size and build time for each build. `clean.cmd` deletes `build\` and `dist\`
for every toolchain in one go.

You can also open `Awake.slnx` in Visual Studio (see [Requirements](#requirements)). The project puts release
builds in the same `dist\msvc-<arch>\` folders, with the languages, `LICENSE`, this README and its screenshots, but
not `langcheck.exe`.

Debug and AddressSanitizer builds understand `--selftest`: Awake opens and closes Settings (visiting every tab) and
About 200 times, then checks that GDI objects, USER objects, handles and private memory are back where they started.
These builds also honour `AWAKE_TEST_INSTANCE=1`, which lets a test copy run next to the copy you're actually using.

### Source layout

```
src/app/            entry point, the app controller (hidden window, timers), tray icon and tray menu
src/core/           platform-independent logic covered by the unit tests: modes, schedule, durations,
                    settings model, INI parser, translations
src/system/         Windows integration: keep-awake engine, lock and power conditions, settings file,
                    startup entry
src/ui/             theme, custom controls, layout helpers, weekly planner, About window
src/ui/settings/    the Settings window and one class per tab
src/util/           small helpers: handle wrappers, COM pointer, fixed-size strings
tests/              unit tests (a tiny self-contained test runner)
tools/              langcheck, the language file checker
languages/          translations
res/                icon, manifest, version information
```

### How Awake keeps the PC awake

Both methods live in `src/system/keep_awake.cpp`. Awake doesn't use `SetThreadExecutionState`.

- **Input** (*Pretend I'm still using the PC*): a timer set with `SetCoalescableTimer` fires when the idle time
  reported by `GetLastInputInfo` can reach the threshold. Awake doesn't poll: if you've used the PC in the
  meantime, it re-arms the timer for the time that's left. Once you've been idle long enough, Awake calls
  `SendInput` with:
  - a single `KEYEVENTF_KEYUP` event for the chosen virtual key (F15 by default);
  - with *Press and release the key fully*, a key-down followed by a key-up;
  - with the mouse nudge, a zero-distance `MOUSEEVENTF_MOVE`. If that doesn't reset the idle timer, Awake moves
    the mouse one pixel and back in the same call.

  Every injected event is tagged in `dwExtraInfo`. 250 ms later Awake checks that `GetLastInputInfo` moved. If it
  didn't, for example because UIPI blocks input while an elevated window is in the foreground, Awake holds a power
  request until injection works again.
- **Power request** (*Just keep the PC and screen on*): `PowerCreateRequest` with a localised reason string, then
  `PowerSetRequest` for `PowerRequestSystemRequired` and `PowerRequestDisplayRequired`, released with
  `PowerClearRequest`. This is what `powercfg /requests` lists. With the Input method, Awake also holds a power
  request while the session is locked (unless *Pause while the PC is locked* is on), because injected input
  can't reach a locked desktop.

The conditions come from `WTSRegisterSessionNotification` (lock and unlock), and from
`RegisterPowerSettingNotification` with `GUID_ACDC_POWER_SOURCE` plus `GetSystemPowerStatus` (battery or mains).
After an unattended wake (`PBT_APMRESUMEAUTOMATIC`), Awake does nothing until a user is back (a
`PBT_APMRESUMESUSPEND`, or the session being unlocked or signed in to), so a scheduled wake-up doesn't keep the PC
on.

### Graphics

The weekly planner is drawn with Direct2D. It uses the graphics card through a single Direct3D 11 device shared
for the whole session, and falls back to Direct2D's software renderer if the card isn't available or keeps
failing. The device isn't released until Awake exits: re-creating it every time the window opens leaks handles in
the graphics driver.

The environment variable `AWAKE_D2D` picks the renderer, for diagnostics:

- `AWAKE_D2D=software` always uses Direct2D's software renderer and never touches the graphics card.
- `AWAKE_D2D=hardware` asks for the graphics card. That's already the default, so it only matters in a build that
  changes the default (`kHardwareByDefault` in `src/ui/planner.cpp`). Awake still falls back to the software
  renderer if the card fails.

## Adding or improving a translation

Translations live in the `languages` folder next to the exe. Each one is a UTF-8 text file named after its
language tag, for example `sk.ini` for Slovak or `pt-BR.ini` for Brazilian Portuguese.

1. Copy `languages\en.ini` to a new file, say `languages\sk.ini`.
2. In the `[Language]` section, set `Name` to the language's own name (`Slovenčina`), `EnglishName` to its English
   name, `Locale` to a Windows locale name (`sk-SK`) and `Direction` to `LTR`, or `RTL` for languages written
   right to left. Leave `FormatVersion=1` as it is.
3. Translate every value in the `[Strings]` section. Don't touch the keys to the left of the `=` sign.
4. Check your file with `langcheck.exe`, the language file checker. Every release includes it in its `languages`
   folder, so you don't need a compiler: open a command prompt in the folder where `Awake.exe` is and run
   `languages\langcheck.exe languages`. It reports missing, extra and empty keys, as well as placeholder and
   shortcut-key mistakes, for every file. If you build Awake yourself, `build.cmd test` runs it too.
5. Reopen Settings and choose your language.

A few things worth knowing:

- Values in `[Strings]` are read literally up to the end of the line, so a `;` inside a translation is fine.
  Use `\n` for a line break, `\t` for a tab and `\\` for a backslash.
- Awake fills in `{0}`, `{1}` and so on (a time, a duration, a key name). Keep every one of them, in whatever
  order your grammar needs. To see exactly what a placeholder will contain, look at the `;` comment above its key
  in `en.ini`: every key with a placeholder has one. For example, the `{0}` in `tooltip.active_left`
  (`Awake: Active, {0} left`) is always a number with abbreviated units, such as `1 h 12 min`. That matters in
  languages where a word such as "left" agrees in gender or number with what it refers to.
- `&` marks the letter used as the keyboard shortcut for a menu item, label or button. Keep exactly one wherever
  the English has one, and try not to use the same letter twice in the same menu or window. The `设置(&S)` style
  used in Chinese and Japanese works too.
- Each of the default durations has its own key, so you can use the right plural form for each number. Durations
  that users add themselves are shown with the short unit names (`unit.h` and `unit.min`).
- Use the words Windows itself uses in your language, such as its names for sleep, lock and Settings.
- If a key is missing or empty, Awake shows the English text instead. A file with no `[Language]` or `[Strings]`
  section, or with a newer `FormatVersion`, is ignored.

**New translations and corrections are very welcome!**

## License

Awake is released under the MIT License. See [LICENSE](LICENSE).

Copyright (c) 2026 [Salvatore Meschini](https://github.com/salvatoremeschini)
