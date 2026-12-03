// Notification-area icon (NOTIFYICON_VERSION_4, identified by uID; no guidItem so portable copies work).
// (C) 2026 Salvatore Meschini. MIT License.
#pragma once

#include "util/win.h"

#include <shellapi.h>

class TrayIcon {
public:
    static constexpr UINT kId = 1;

    void Init(HWND owner, UINT callbackMessage) {
        owner_ = owner;
        callback_ = callbackMessage;
    }
    // NIM_ADD + NIM_SETVERSION. Fails while Explorer is not ready yet.
    bool Add(HICON icon, const wchar_t* tip);
    // Changes the icon and/or tooltip (no-op when nothing changed). Returns false when the shell rejected the
    // change; the icon then has to be added again.
    bool Update(HICON icon, const wchar_t* tip);
    void Remove();
    void ShowNotification(const wchar_t* title, const wchar_t* text);
    bool Added() const { return added_; }
    // Explorer restarted: our icon is gone.
    void MarkLost() { added_ = false; }

private:
    void Fill(NOTIFYICONDATAW& nid, UINT flags) const;
    HWND owner_ = nullptr;
    UINT callback_ = 0;
    bool added_ = false;
    HICON icon_ = nullptr;
    wchar_t tip_[128] = L"";
};
