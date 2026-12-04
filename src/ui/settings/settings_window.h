// Settings window: vertical navigation tabs on the left, one page per tab on the right, Save/Cancel at the bottom.
// Every page edits the same draft; Save validates all pages, applies everything at once and closes the window.
// (C) 2026 Salvatore Meschini. MIT License.
#pragma once

#include "ui/layout.h"
#include "ui/settings/page.h"
#include "ui/window.h"

#include <memory>

class SettingsWindow : public Window {
public:
    SettingsWindow();
    ~SettingsWindow() override;
    bool Create(PageId initial);
    void ApplyTheme() override;
    void Relocalize() override;
    bool PreTranslate(MSG& msg) override;

    void SelectPage(PageId page, bool focusNav = false);
    PageId CurrentPage() const { return current_; }
    // The mode changed from the tray menu.
    void OnModeChanged();

private:
    LRESULT OnMessage(UINT msg, WPARAM wp, LPARAM lp) override;
    // Returns false when a page could not be created (out of window handles, for example).
    bool CreateControls();
    void Layout();
    // The smallest client size that shows every page without clipping (re-computed when fonts or DPI change).
    void ComputeMinimumSize();
    void OnSave();
    void SavePosition();
    void OnFontsChanged();

    SettingsDraft draft_;
    ui::Fonts fonts_;
    std::unique_ptr<Page> pages_[kPageCount];
    HWND nav_[kPageCount]{};
    HWND status_ = nullptr, btnSave_ = nullptr, btnCancel_ = nullptr;
    PageId current_ = PageId::General;
    int minClientW_ = 0, minClientH_ = 0;
    bool keepDraft_ = false;  // Relocalize: re-create the window without reloading the draft
    bool shown_ = false;      // Create finished: the position is worth saving when the window closes
};
