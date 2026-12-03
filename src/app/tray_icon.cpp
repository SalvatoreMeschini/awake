// Notification-area icon.
// (C) 2026 Salvatore Meschini. MIT License.
#include "app/tray_icon.h"

#include "util/wstr.h"

void TrayIcon::Fill(NOTIFYICONDATAW& nid, UINT flags) const {
    nid = {};
    nid.cbSize = sizeof(nid);
    nid.hWnd = owner_;
    nid.uID = kId;
    nid.uFlags = flags;
    nid.uCallbackMessage = callback_;
    nid.hIcon = icon_;
    CopyStr(nid.szTip, std::size(nid.szTip), tip_);
}

bool TrayIcon::Add(HICON icon, const wchar_t* tip) {
    icon_ = icon;
    CopyStr(tip_, std::size(tip_), tip ? tip : L"");
    NOTIFYICONDATAW nid;
    Fill(nid, NIF_MESSAGE | NIF_ICON | NIF_TIP | NIF_SHOWTIP);
    if (!::Shell_NotifyIconW(NIM_ADD, &nid)) {
        // An icon from a previous instance of Explorer may still be registered: replace it.
        ::Shell_NotifyIconW(NIM_DELETE, &nid);
        if (!::Shell_NotifyIconW(NIM_ADD, &nid)) return false;
    }
    nid.uVersion = NOTIFYICON_VERSION_4;
    ::Shell_NotifyIconW(NIM_SETVERSION, &nid);
    added_ = true;
    return true;
}

bool TrayIcon::Update(HICON icon, const wchar_t* tip) {
    const bool sameIcon = icon == icon_;
    const bool sameTip = std::wstring_view(tip ? tip : L"") == std::wstring_view(tip_);
    if (sameIcon && sameTip) return true;
    icon_ = icon;
    CopyStr(tip_, std::size(tip_), tip ? tip : L"");
    if (!added_) return true;
    NOTIFYICONDATAW nid;
    Fill(nid, NIF_ICON | NIF_TIP | NIF_SHOWTIP);
    if (::Shell_NotifyIconW(NIM_MODIFY, &nid)) return true;
    added_ = false;
    return false;
}

void TrayIcon::Remove() {
    if (!owner_) return;  // removed even when an update failed, so no ghost icon is left behind
    NOTIFYICONDATAW nid;
    Fill(nid, 0);
    ::Shell_NotifyIconW(NIM_DELETE, &nid);
    added_ = false;
}

void TrayIcon::ShowNotification(const wchar_t* title, const wchar_t* text) {
    if (!added_) return;
    NOTIFYICONDATAW nid;
    Fill(nid, NIF_INFO | NIF_SHOWTIP);
    nid.dwInfoFlags = NIIF_INFO | NIIF_RESPECT_QUIET_TIME;
    CopyStr(nid.szInfoTitle, std::size(nid.szInfoTitle), title);
    CopyStr(nid.szInfo, std::size(nid.szInfo), text);
    ::Shell_NotifyIconW(NIM_MODIFY, &nid);
}
