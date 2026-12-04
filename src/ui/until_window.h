// The "Active until" window: pick a day and a time, see what will happen, then Start.
// (C) 2026 Salvatore Meschini. MIT License.
#pragma once

#include "ui/layout.h"
#include "ui/window.h"

class UntilWindow : public Window {
public:
    UntilWindow();
    ~UntilWindow() override;
    bool Create();
    void ApplyTheme() override;
    void Relocalize() override;

private:
    LRESULT OnMessage(UINT msg, WPARAM wp, LPARAM lp) override;
    void Layout();
    // The day list: today, tomorrow and the following days, starting from today's date.
    void FillDays();
    // Selects the day and writes the time of 'local'.
    void SetTarget(const SYSTEMTIME& local);
    // The suggested target when the window opens: the running one, else the most recent time, else in about an hour.
    SYSTEMTIME InitialTarget() const;
    // Reads the time field (false when it can't be read).
    bool ReadTime(int& minuteOfDay) const;
    // Reads the day and the time. False when the time can't be read or has passed.
    bool ReadTarget(SYSTEMTIME& local, int& minuteOfDay, uint64_t& utc) const;
    // The line under the time field, the summary and the Start button follow what is typed.
    void Update();
    void FindQuickPicks();
    void StepTime(int direction);
    void Start();

    ui::Fonts fonts_;
    RECT cards_[2]{};
    int cardCount_ = 0;
    int summaryH_ = 0;  // never shrinks while the window is open, so it doesn't jump while typing
    SYSTEMTIME today_{};
    wchar_t am_[16] = L"", pm_[16] = L"";
    SYSTEMTIME quickEnd_{}, quickStart_{};
    bool hasQuickEnd_ = false, hasQuickStart_ = false;
    bool formatting_ = false;  // the time field is being rewritten by the window itself

    HWND iconDay_ = nullptr, lblDay_ = nullptr, descDay_ = nullptr, cmbDay_ = nullptr;
    HWND iconTime_ = nullptr, lblTime_ = nullptr, descTime_ = nullptr, edtTime_ = nullptr, spnTime_ = nullptr;
    HWND lblQuick_ = nullptr, lnkEnd_ = nullptr, lnkStart_ = nullptr;
    HWND summary_ = nullptr;
    HWND btnStart_ = nullptr, btnCancel_ = nullptr;
};
