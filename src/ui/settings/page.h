// Settings pages: the base class shared by the tabs of the Settings window.
// A page is a child window (WS_EX_CONTROLPARENT, so Tab and mnemonics reach its controls) that edits a shared
// draft of the settings. Nothing is applied until the user selects Save.
// (C) 2026 Salvatore Meschini. MIT License.
#pragma once

#include "core/i18n.h"
#include "core/settings.h"
#include "ui/layout.h"

#include <cstdint>

// The working copy edited by every page.
struct SettingsDraft {
    Settings settings;
    bool autostart = false;  // the Run entry (not stored in the INI)
    bool follow = false;     // Save switches to Scheduled mode (or out of it)
};

enum class PageId : uint8_t { General, KeepAwake, Pause, Durations, Schedule };
constexpr int kPageCount = 5;

class Page {
public:
    Page(SettingsDraft& draft, const ui::Fonts& fonts, S title) : draft_(draft), fonts_(fonts), titleId_(title) {}
    virtual ~Page();
    Page(const Page&) = delete;
    Page& operator=(const Page&) = delete;

    bool Create(HWND parent);
    HWND Hwnd() const { return hwnd_; }

    // Positions the controls for a page of width x height pixels. Returns the height the content needs.
    int Layout(int width, int height);
    // Re-runs the last layout (after the page changed its own content).
    void Relayout();

    // Draft -> controls.
    virtual void Load() = 0;
    // Controls -> draft. Returns false and sets 'invalid' to the offending control when a value is not valid.
    virtual bool Store(HWND& invalid) = 0;
    // The page became visible.
    virtual void OnShow() {}
    // The mode changed from the tray menu while Settings is open.
    virtual void OnModeChanged() {}
    // The page window is being destroyed (its controls still exist).
    virtual void OnDestroy() {}

    virtual void ApplyTheme();
    // The window's fonts were re-created (DPI change).
    virtual void OnFontsChanged();

protected:
    // Creates the page's controls. Returns false when the page cannot work (the planner could not be created).
    virtual bool Build() = 0;
    // Lays out the content below the page title.
    virtual void DoLayout(ui::Stack& s, int height) = 0;
    // Extra height the page may need later (e.g. rows that can still be added), for the window's minimum size.
    virtual int ReserveHeight() const { return 0; }
    virtual void OnCommand(int id, int code, HWND ctl) {
        (void)id;
        (void)code;
        (void)ctl;
    }
    // Lets a page override the colours of one of its statics. Return nullptr for the default.
    virtual HBRUSH OnCtlColor(HDC dc, HWND ctl) {
        (void)dc;
        (void)ctl;
        return nullptr;
    }
    virtual LRESULT OnMessage(UINT msg, WPARAM wp, LPARAM lp);

    // Creates a child control on the page.
    HWND Add(const wchar_t* cls, const wchar_t* text, DWORD style, int id, DWORD exStyle = 0);
    // Statics: a card title (with mnemonic), a card description, a header or paragraph on the background.
    // A title with a 'glyph' also gets a row icon (see IconFor).
    HWND AddTitle(S text, wchar_t glyph = 0);
    HWND AddDesc(S text);
    HWND AddToggle(S text, int id);
    // The row icon created with 'title', or nullptr.
    HWND IconFor(HWND title) const;
    // Dims or restores a row title and its icon together.
    void SetTitleDimmed(HWND title, bool dimmed) const;
    UINT Dpi() const;
    int S_(int dip) const { return ui::Scale(dip, Dpi()); }
    // Height of a single-line edit/combo in this font.
    int FieldHeight() const;

    SettingsDraft& draft_;
    const ui::Fonts& fonts_;
    HWND hwnd_ = nullptr;
    HWND title_ = nullptr;
    HWND tip_ = nullptr;

private:
    static LRESULT CALLBACK Proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp);

    S titleId_;
    RECT cards_[ui::Stack::kMaxCards]{};
    int cardCount_ = 0;
    int lastWidth_ = 0, lastHeight_ = 0;
    int nextTitleId_ = ui::kIdCardTitleFirst;
    int nextDescId_ = ui::kIdCardDescFirst;
    struct RowIcon {
        HWND title, icon;
    };
    static constexpr int kMaxRowIcons = 8;
    RowIcon rowIcons_[kMaxRowIcons]{};
    int rowIconCount_ = 0;
};
