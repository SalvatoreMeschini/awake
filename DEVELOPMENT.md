# Awake: notes for developers

Awake is plain C++20 on top of the Win32 API, with no frameworks and no third-party libraries. I've tried to keep
the code small and readable, and the comments explain why things are done the way they are, not just what they do,
so you should find your way around quickly. If something is unclear, or you'd like to fix or improve something,
open an issue or a pull request on [GitHub](https://github.com/salvatoremeschini/awake). I'll be glad to hear
from you.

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
copied to `dist\<toolchain>-<arch>\` along with the `languages` folder, `LICENSE`, the README with its screenshots
(in `docs\`) and `languages\langcheck.exe`, the language file checker for translators. When it's done, the script
prints a table with the result, exe size and build time for each build. `clean.cmd` deletes `build\` and `dist\`
for every toolchain in one go.

You can also open `Awake.slnx` in Visual Studio (see [Requirements](#requirements)). The project puts release
builds in the same `dist\msvc-<arch>\` folders, with the languages, `LICENSE`, the README and its screenshots, but
not `langcheck.exe`.

Debug and AddressSanitizer builds understand `--selftest`: Awake opens and closes Settings (visiting every tab) and
About 200 times, then checks that GDI objects, USER objects, handles and private memory are back where they started.
These builds also honour `AWAKE_TEST_INSTANCE=1`, which lets a test copy run next to the copy you're actually using.

## Source layout

```
src/app/            entry point, the app controller (hidden window, timers), tray icon and tray menu
src/core/           platform-independent logic covered by the unit tests: modes, schedule, durations,
                    Active until (times of day, recent times), settings model, INI parser, translations
src/system/         Windows integration: keep-awake engine, lock and power conditions, settings file,
                    startup entry
src/ui/             theme, custom controls, layout helpers, weekly planner, About and Active until windows
src/ui/settings/    the Settings window and one class per tab
src/util/           small helpers: handle wrappers, COM pointer, fixed-size strings
tests/              unit tests (a tiny self-contained test runner)
tools/              langcheck, the language file checker
languages/          translations
res/                icon, manifest, version information
```

## How Awake keeps the PC awake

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
- **System only** (*Keep the PC on, but let the screen turn off*): the same power request with
  `PowerRequestSystemRequired` alone, so the display timeout still applies. Requests are counted, so each type is
  set at most once and cleared only if it was set; switching methods while active sets or clears just the display
  part. Input can't be combined with this: Windows has a single idle timer for sleep and the display, and any
  injected input resets both.

*Turn off the screen now* in the tray menu waits one second (so the click or key that chose it doesn't turn the
screen straight back on), then calls `DefWindowProc` with `WM_SYSCOMMAND` / `SC_MONITORPOWER` (2 = off) on the
hidden window. It's offered only with the methods that don't inject input.

The conditions come from `WTSRegisterSessionNotification` (lock and unlock), and from
`RegisterPowerSettingNotification` with `GUID_ACDC_POWER_SOURCE` plus `GetSystemPowerStatus` (battery or mains).
After an unattended wake (`PBT_APMRESUMEAUTOMATIC`), Awake does nothing until a user is back (a
`PBT_APMRESUMESUSPEND`, or the session being unlocked or signed in to), so a scheduled wake-up doesn't keep the PC
on.

## Timers

*Active for* and *Inactive for* count down on `GetTickCount64`, so they last as long as they say whatever the
clock does, and they aren't saved. *Active until* is a point on the wall clock instead: the target is a UTC
`FILETIME` (converted from the local day and time with `TzSpecificLocalTimeToSystemTime`, so daylight saving
changes in between are handled), it's saved as `ActiveUntil` and resumed at startup while it's still ahead. Both
kinds share one coalescable timer (`ClampTimer` keeps it under the 24.8-day limit; a later target re-arms when it
fires), and a clock change (`WM_TIMECHANGE`) or a resume from sleep evaluates the target again.

## Graphics

The weekly planner is drawn with Direct2D. It uses the graphics card through a single Direct3D 11 device shared
for the whole session, and falls back to Direct2D's software renderer if the card isn't available or keeps
failing. The device isn't released until Awake exits: re-creating it every time the window opens leaks handles in
the graphics driver.

The environment variable `AWAKE_D2D` picks the renderer, for diagnostics:

- `AWAKE_D2D=software` always uses Direct2D's software renderer and never touches the graphics card.
- `AWAKE_D2D=hardware` asks for the graphics card. That's already the default, so it only matters in a build that
  changes the default (`kHardwareByDefault` in `src/ui/planner.cpp`). Awake still falls back to the software
  renderer if the card fails.
