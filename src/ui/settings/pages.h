// The pages of the Settings window.
// (C) 2026 Salvatore Meschini. MIT License.
#pragma once

#include "core/durations.h"
#include "ui/planner.h"
#include "ui/settings/page.h"

// General: language, theme, start with Windows, show all notification area icons.
class GeneralPage : public Page {
public:
    GeneralPage(SettingsDraft& d, const ui::Fonts& f) : Page(d, f, S::SetGeneral) {}
    void Load() override;
    bool Store(HWND& invalid) override;

private:
    bool Build() override;
    void DoLayout(ui::Stack& s, int height) override;
    void OnCommand(int id, int code, HWND ctl) override;
    void UpdateAutostartHint();
    void ShowAllTrayIcons();

    i18n::LangInfo langs_[i18n::kMaxLanguages];
    int langCount_ = 0;
    HWND lblLang_ = nullptr, descLang_ = nullptr, cmbLang_ = nullptr;
    HWND lblTheme_ = nullptr, descTheme_ = nullptr, cmbTheme_ = nullptr;
    HWND lblAuto_ = nullptr, descAuto_ = nullptr, hintAuto_ = nullptr, chkAuto_ = nullptr;
    // Windows 11 22H2 and later only: the row is hidden elsewhere.
    bool iconsSupported_ = false;
    HWND lblIcons_ = nullptr, descIcons_ = nullptr, msgIcons_ = nullptr, btnIcons_ = nullptr;
};

// How to keep the PC awake: method, key, full key press, idle time.
class KeepAwakePage : public Page {
public:
    KeepAwakePage(SettingsDraft& d, const ui::Fonts& f) : Page(d, f, S::SetMethod) {}
    void Load() override;
    bool Store(HWND& invalid) override;

private:
    bool Build() override;
    void DoLayout(ui::Stack& s, int height) override;
    void OnCommand(int id, int code, HWND ctl) override;
    void UpdateEnabling();

    bool customInvalid_ = false, idleInvalid_ = false;
    HWND rdoInput_ = nullptr, rdoPower_ = nullptr, rdoSystem_ = nullptr, rdoBoth_ = nullptr;
    HWND lblKey_ = nullptr, descKey_ = nullptr, cmbKey_ = nullptr;
    HWND lblCustom_ = nullptr, descCustom_ = nullptr, edtCustom_ = nullptr;
    HWND lblFull_ = nullptr, descFull_ = nullptr, chkFull_ = nullptr;
    HWND lblIdle_ = nullptr, descIdle_ = nullptr, edtIdle_ = nullptr, spnIdle_ = nullptr;
};

// When to pause: locked session, battery.
class PausePage : public Page {
public:
    PausePage(SettingsDraft& d, const ui::Fonts& f) : Page(d, f, S::SetPause) {}
    void Load() override;
    bool Store(HWND& invalid) override;

private:
    bool Build() override;
    void DoLayout(ui::Stack& s, int height) override;

    HWND lblLocked_ = nullptr, descLocked_ = nullptr, chkLocked_ = nullptr;
    HWND lblAc_ = nullptr, descAc_ = nullptr, chkAc_ = nullptr;
};

// Timer durations: the list shown by the "Active for" and "Inactive for" menus.
// Every duration is a row with an hours field, a minutes field and a bin button; "Add a duration" appends a row and
// puts the cursor in it. The list is sorted (and duplicates merged) when the settings are saved.
class DurationsPage : public Page {
public:
    DurationsPage(SettingsDraft& d, const ui::Fonts& f) : Page(d, f, S::DurTitle) {}
    void Load() override;
    bool Store(HWND& invalid) override;
    void OnFontsChanged() override;
    void OnDestroy() override;

private:
    struct Row {
        HWND hours, hoursSpin, hoursUnit, minutes, minutesSpin, minutesUnit, remove;
    };

    bool Build() override;
    void DoLayout(ui::Stack& s, int height) override;
    int ReserveHeight() const override;
    void OnCommand(int id, int code, HWND ctl) override;
    HBRUSH OnCtlColor(HDC dc, HWND ctl) override;
    LRESULT OnMessage(UINT msg, WPARAM wp, LPARAM lp) override;
    void RemoveRow(size_t row);

    // Copies the fields into list_ (normalising minutes >= 60 into hours) without validating.
    void ReadRows();
    // Shows count rows with the values of list_, updates names, buttons and messages.
    void ShowRows();
    void SetRow(size_t i, uint32_t minutes);
    void UpdateNames(size_t i);
    void SetMessage(const wchar_t* text, bool error);

    durations::List list_;
    Row rows_[durations::kMaxCount]{};
    HWND desc_ = nullptr, btnAdd_ = nullptr, btnReset_ = nullptr, message_ = nullptr, note_ = nullptr;
    bool messageIsError_ = false;
    int rowHeight_ = 0;
    int columns_ = 1;
    bool loading_ = false;
};

// Weekly schedule: the planner, presets and the "Follow this schedule" toggle.
class SchedulePage : public Page {
public:
    SchedulePage(SettingsDraft& d, const ui::Fonts& f) : Page(d, f, S::SchTitle) {}
    void Load() override;
    bool Store(HWND& invalid) override;
    void OnModeChanged() override;
    void ApplyTheme() override;
    Planner& GetPlanner() { return planner_; }

private:
    bool Build() override;
    void DoLayout(ui::Stack& s, int height) override;
    int ReserveHeight() const override;
    void OnCommand(int id, int code, HWND ctl) override;
    void UpdateSummary();

    Planner planner_;
    bool followTouched_ = false;
    int plannerMinHeight_ = 0;
    HWND descPage_ = nullptr;
    HWND lblFollow_ = nullptr, descFollow_ = nullptr, chkFollow_ = nullptr, hint_ = nullptr;
    HWND btnWork_ = nullptr, btnAll_ = nullptr, btnClear_ = nullptr, summary_ = nullptr;
};
