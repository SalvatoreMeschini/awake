// About window.
// (C) 2026 Salvatore Meschini. MIT License.
#pragma once

#include "ui/layout.h"
#include "ui/window.h"
#include "util/wstr.h"

class AboutWindow : public Window {
public:
    AboutWindow();
    ~AboutWindow() override;
    bool Create();
    void ApplyTheme() override;
    void Relocalize() override;

private:
    LRESULT OnMessage(UINT msg, WPARAM wp, LPARAM lp) override;
    void Layout();
    void CopyInfo();
    void CreateLed();

    ui::Fonts fonts_;
    RECT card_{};
    RECT led_{};
    UniqueBitmap ledBitmap_;
    int ledSize_ = 0;
    WBuf<32> version_;

    HWND name_ = nullptr, version_s_ = nullptr, tagline_ = nullptr, copyright_ = nullptr, license_ = nullptr;
    HWND built_ = nullptr, compiler_ = nullptr, arch_ = nullptr;
    HWND btnCopy_ = nullptr, btnClose_ = nullptr;
};
