// Backdrop.h - Windows 11 Mica / Acrylic backdrop support (Win32 + WTL)

#ifndef ZIP7_INC_BACKDROP_H
#define ZIP7_INC_BACKDROP_H

#include "../../../Common/MyWindows.h"

enum class EBackdropMode : UINT
{
  None = 0,
  Mica = 1,
  Acrylic = 2,
  Tabbed = 3
};

// Current configured backdrop mode (persisted in the registry).
EBackdropMode Backdrop_GetMode();
void Backdrop_SetMode(EBackdropMode mode);

// Apply the current (or specified) backdrop to the main window.
void Backdrop_ApplyToWindow(HWND hwnd);
void Backdrop_ApplyToWindow(HWND hwnd, EBackdropMode mode);

// Apply dark title bar / acrylic to an owned dialog.
void Backdrop_ApplyToDialog(HWND hwnd);

// Must be called in WM_CREATE before child controls are created, so
// comctl32 initializes them with the correct dark/light theme.
void Backdrop_OnWindowCreate(HWND hwnd);

// Call from WM_SETTINGCHANGE / WM_DWMCOMPOSITIONCHANGED.
void Backdrop_OnSettingChange(LPARAM lParam);
void Backdrop_RefreshTheme(HWND hwnd);
void Backdrop_RefreshDialog(HWND hwnd);

// Deferred refresh message posted after system theme change notifications,
// so DWM attributes are not modified while the system message is dispatching.
#ifndef Z7_WM_BACKDROP_REFRESH
#define Z7_WM_BACKDROP_REFRESH (WM_APP + 0x2B7)
#endif

// Returns true while the client area is painted by the DWM backdrop.
bool Backdrop_ClientIsTransparent(HWND hwnd);

// True if the running OS is Windows 11 (build 22000+).
bool Backdrop_IsWindows11();

#endif
