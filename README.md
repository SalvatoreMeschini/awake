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

![The tray menu, with the Active until submenu open (dark theme)](docs/tray-menu.png) ![The tray menu, with the Active until submenu open (light theme)](docs/tray-menu-light.png)

## Features

- A coloured LED in the notification area tells you what's going on at a glance:
  - **green**: Awake is keeping the PC awake;
  - **amber**: it's keeping the PC awake for a while, or because your weekly schedule says so;
  - **red**: it isn't doing anything right now.
- Keep the PC awake until you say otherwise (**Active**), for a set time (**Active for**), until a date and time you
  choose (**Active until**), or on a weekly schedule. You can also let it sleep normally for a while
  (**Inactive for**). When a timer runs out, Awake goes back to whatever it was doing before.
- You choose the times offered by **Active for** and **Inactive for**.
- Several ways to keep the PC awake, including one that lets the screen turn off while downloads and backups keep
  running (see [Settings](#settings)).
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
| Active until | Keeps the PC awake until a date and time, then goes back to the previous mode. The submenu offers your last three times at their next occurrence (*Today, 18:00*) and *Choose date and time...*, which opens a small window: pick the day (today or up to four weeks ahead), type the time the way you like (`18:00`, `1800`, `6 pm`) or step it in quarter hours with the arrow keys, and check the summary before you press *Start*. Shortcuts there take the end or the start of your scheduled active times. While it runs, the item shows the end time; click it in the submenu to stop early. It carries on after a restart as long as the time is still ahead. |
| Inactive for | Lets the PC sleep normally for the time you pick, then goes back to the previous mode. |
| Turn off the screen now | Turns the screen off a second later; any key or mouse movement turns it back on. Shown only when the method doesn't press keys (see *Keep awake* below), because a key press would turn the screen straight back on. |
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
- *Keep the PC on, but let the screen turn off*: like the previous one, but Awake only asks Windows not to sleep,
  so the screen turns off after the usual timeout while downloads, backups and other programs keep running. Chat
  apps will show you as "Away". If *Pause while the PC is locked* is also on and Windows locks when the screen
  turns off, the PC can sleep once it locks.
- *Both (strongest)*: uses *Pretend I'm still using the PC* and *Just keep the PC and screen on* at once.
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
| `[KeepAwake]` | `Mode` | `Off`, `Active` or `Scheduled`. The *Active for* and *Inactive for* timers are never saved; *Active until* is saved in `ActiveUntil`. | `Active` |
| | `Method` | `Input` (*Pretend I'm still using the PC*), `PowerRequest` (*Just keep the PC and screen on*), `SystemOnly` (*Keep the PC on, but let the screen turn off*) or `Both`. | `Input` |
| | `Key` | `F13` to `F24`, `MouseNudge`, or a virtual-key code in hexadecimal such as `0x7E`. Keys that could cause trouble are refused. | `F15` |
| | `FullKeyPress` | `1` sends a full key press instead of only the key release. | `0` |
| | `IdleSeconds` | Seconds of inactivity before Awake steps in, `10` to `590`. | `50` |
| | `PauseWhenLocked` | `1` lets the PC sleep while it's locked. | `0` |
| | `OnlyOnAC` | `1` makes Awake do nothing on battery. | `0` |
| | `Durations` | The *Active for* and *Inactive for* times as `hours:minutes`, separated by commas: up to 16, from `0:01` to `99:59`. Written only when it differs from the defaults. | 5, 15, 30, 45 min, 1, 2, 4, 6, 8, 12, 24 h |
| | `ActiveUntil` | When the running *Active until* ends, in UTC: `2026-12-07T08:00Z`. `Mode` holds the mode it goes back to. Written only while it runs. | None |
| | `RecentUntil` | The last three *Active until* times of day, most recent first: `18:00,09:00`. Written only when there are any. | None |
| `[Schedule]` | `WorkDays` | The days that make up the working week, from `Mon`, `Tue`, `Wed`, `Thu`, `Fri`, `Sat`, `Sun`. The Work week button, *Copy to working days* and a new schedule use them. Written only when set. | From your Windows *Country or region* |
| | `Mon` ... `Sun` | The marked times as `HH:MM-HH:MM` ranges separated by commas, on half hours (`24:00` is a valid end). Empty means nothing marked. When the section has any day keys, a missing day counts as empty. | 09:00-17:00 on working days |
| `[Windows]` | `SettingsPos` | Where the Settings window was last closed: `x,y,width,height` in screen pixels. | Centred on the monitor with the mouse pointer |

## For developers

Want to build Awake yourself, find your way around the source code, or see how it keeps the PC awake? That's all in
[DEVELOPMENT.md](https://github.com/salvatoremeschini/awake/blob/main/DEVELOPMENT.md).

## What's new

Each version's new features, changes and fixes are listed in
[CHANGELOG.md](https://github.com/salvatoremeschini/awake/blob/main/CHANGELOG.md).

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
