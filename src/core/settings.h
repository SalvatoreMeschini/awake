// Settings model, defaults and INI (de)serialisation. Pure logic, unit-tested.
// Where the file lives and how it is written is in system/settings_store.h.
// (C) 2026 Salvatore Meschini. MIT License.
#pragma once

#include "util/win.h"
#include "core/durations.h"
#include "core/mode.h"
#include "core/schedule.h"
#include "core/until.h"
#include "util/wstr.h"

#include <cstdint>
#include <string_view>

namespace ini {
class Document;
class Writer;
}  // namespace ini

enum class Theme : uint8_t { System, Light, Dark };
// SystemOnly: a power request for the PC only, so the screen turns off as usual.
enum class Method : uint8_t { Input, PowerRequest, Both, SystemOnly };

// True for the methods that press a key (or nudge the mouse) while the user is idle.
constexpr bool UsesInput(Method m) { return m == Method::Input || m == Method::Both; }

struct KeySpec {
    uint8_t vk = VK_F15;
    bool mouse = false;  // "Invisible mouse nudge (no key)"
    bool operator==(const KeySpec&) const = default;
};

// A window rectangle in screen coordinates (w/h of 0 = default size).
struct WindowPos {
    int x = 0, y = 0, w = 0, h = 0;
    bool valid = false;
};

constexpr int kIdleMin = 10;
constexpr int kIdleMax = 590;
constexpr int kIdleDefault = 50;
constexpr size_t kMaxPath = 1024;

struct Settings {
    bool firstRunDone = false;
    wchar_t language[24] = L"";  // empty = detect on first run
    Theme theme = Theme::System;
    Mode mode = Mode::Active;  // persistent modes only: Off, Active, Scheduled
    Method method = Method::Input;
    KeySpec key;
    bool fullKeyPress = false;
    int idleSeconds = kIdleDefault;
    bool pauseWhenLocked = false;
    bool onlyOnAc = false;
    durations::List durations = durations::Defaults();
    uint64_t activeUntil = 0;   // a running "Active until" (UTC FILETIME), resumed at startup; 0 = none
    until::Recent recentUntil;  // recent "Active until" times of day, for the tray menu
    schedule::WeekMask week = schedule::DefaultWeek();
    schedule::DayMask workDays = 0;  // [Schedule] WorkDays; 0 = follow the Windows region
    WindowPos settingsPos;
};

// Keys that are unsafe or meaningless as keep-alive keys are rejected.
bool IsKeyAllowed(uint32_t vk);
bool IsPresetKey(uint8_t vk);  // F13..F24
bool ParseKey(std::wstring_view text, KeySpec& out);
void FormatKey(const KeySpec& key, wchar_t* out, size_t cap);  // "F15", "MouseNudge", "0x7E"

// The working days used by the default week, the Work week preset and "Copy to working days".
schedule::DayMask EffectiveWorkDays(const Settings& s);

// Fills 's' from a parsed INI. Invalid or out-of-range values keep their defaults.
void ReadSettings(const ini::Document& doc, Settings& s);
void WriteSettings(const Settings& s, ini::Writer& w);
