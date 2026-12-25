// Backdrop.cpp - Windows 11 Mica / Acrylic backdrop support (Win32 + WTL)

#include "StdAfx.h"

#define _WTL_NO_CSTRING
#pragma warning(push)
#pragma warning(disable: 4995) // WTL declares legacy DwmEnableComposition wrapper
#include <atlbase.h>
#include <atlapp.h>
#include <atldwm.h>
#pragma warning(pop)
#include <uxtheme.h>

#include "Backdrop.h"

// WTL's CDwmWindow derives from CDwm, whose constructor requires an
// initialized ATL module. This small base provides the DWM feature check
// without pulling in the ATL module lock, while CDwmImpl from atldwm.h
// still supplies the native DWM operations.
class CBackdropDwmBase : public ATL::CWindow
{
public:
  CBackdropDwmBase(HWND hWnd = NULL) : ATL::CWindow(hWnd) {}
  bool IsDwmSupported() { return true; }
};

class CBackdropDwm : public WTL::CDwmImpl<CBackdropDwm, CBackdropDwmBase>
{
public:
  CBackdropDwm(HWND hWnd = NULL) { Attach(hWnd); }
};

#ifndef DWMWA_USE_IMMERSIVE_DARK_MODE
#define DWMWA_USE_IMMERSIVE_DARK_MODE 20
#endif
#ifndef DWMWA_USE_IMMERSIVE_DARK_MODE_BEFORE_20H1
#define DWMWA_USE_IMMERSIVE_DARK_MODE_BEFORE_20H1 19
#endif
#ifndef DWMWA_WINDOW_CORNER_PREFERENCE
#define DWMWA_WINDOW_CORNER_PREFERENCE 33
#endif
#ifndef DWMWA_BORDER_COLOR
#define DWMWA_BORDER_COLOR 34
#endif
#ifndef DWMWA_SYSTEMBACKDROP_TYPE
#define DWMWA_SYSTEMBACKDROP_TYPE 38
#endif
#ifndef DWMWA_MICA_EFFECT
#define DWMWA_MICA_EFFECT 1029
#endif

#ifndef DWMWCP_DEFAULT
#define DWMWCP_DEFAULT 0
#define DWMWCP_DONOTROUND 1
#define DWMWCP_ROUND 2
#define DWMWCP_ROUNDSMALL 3
#endif

#ifndef DWMSBT_AUTO
#define DWMSBT_AUTO 0
#define DWMSBT_NONE 1
#define DWMSBT_MAINWINDOW 2
#define DWMSBT_TRANSIENTWINDOW 3
#define DWMSBT_TABBEDWINDOW 4
#endif

typedef struct _Z7_ACCENT_POLICY
{
  DWORD AccentState;
  DWORD AccentFlags;
  DWORD GradientColor;
  DWORD AnimationId;
} Z7_ACCENT_POLICY;

typedef struct _Z7_WINDOWCOMPOSITIONATTRIBDATA
{
  DWORD Attrib;
  PVOID pvData;
  SIZE_T cbData;
} Z7_WINDOWCOMPOSITIONATTRIBDATA;

typedef BOOL (WINAPI *Func_SetWindowCompositionAttribute)(HWND, Z7_WINDOWCOMPOSITIONATTRIBDATA *);
typedef LONG (WINAPI *Func_RtlGetVersion)(PRTL_OSVERSIONINFOW);
typedef bool (WINAPI *Func_ShouldAppsUseDarkMode)();
typedef bool (WINAPI *Func_AllowDarkModeForWindow)(HWND, bool);
typedef int  (WINAPI *Func_SetPreferredAppMode)(int);
typedef void (WINAPI *Func_RefreshImmersiveColorPolicyState)();
typedef void (WINAPI *Func_FlushMenuThemes)();

enum
{
  kZ7_PreferredAppMode_Default = 0,
  kZ7_PreferredAppMode_AllowDark = 1,
  kZ7_PreferredAppMode_ForceDark = 2,
  kZ7_PreferredAppMode_ForceLight = 3
};

static EBackdropMode g_BackdropMode = EBackdropMode::Mica;
static bool g_BackdropModeLoaded = false;
static DWORD g_WinBuild = 0;
static bool g_WinBuildLoaded = false;
static bool g_DarkTheme = true;
static bool g_DarkThemeLoaded = false;

static bool g_UxThemeLoaded = false;
static Func_ShouldAppsUseDarkMode g_ShouldAppsUseDarkMode = NULL;
static Func_AllowDarkModeForWindow g_AllowDarkModeForWindow = NULL;
static Func_SetPreferredAppMode g_SetPreferredAppMode = NULL;
static Func_RefreshImmersiveColorPolicyState g_RefreshImmersiveColorPolicyState = NULL;
static Func_FlushMenuThemes g_FlushMenuThemes = NULL;
static Func_SetWindowCompositionAttribute g_SetWindowCompositionAttribute = NULL;
static int g_LastPreferredAppMode = -1;
static bool g_DarkThemeApplied = false;
static bool g_ThemePass = false;
static bool g_RefreshInProgress = false;

class Z7_RefreshGuard
{
  bool _active;
public:
  Z7_RefreshGuard(): _active(!g_RefreshInProgress) { if (_active) g_RefreshInProgress = true; }
  ~Z7_RefreshGuard() { if (_active) g_RefreshInProgress = false; }
  bool IsActive() const { return _active; }
};

static void EnsureUxTheme()
{
  if (g_UxThemeLoaded)
    return;
  g_UxThemeLoaded = true;
  // Keep uxtheme.dll loaded for the lifetime of the process; the ordinals
  // below are the Windows 10 1809+ dark-mode APIs.
  const HMODULE h = ::LoadLibraryW(L"uxtheme.dll");
  if (!h)
    return;
  g_ShouldAppsUseDarkMode = (Func_ShouldAppsUseDarkMode)::GetProcAddress(h, MAKEINTRESOURCEA(132));
  g_AllowDarkModeForWindow = (Func_AllowDarkModeForWindow)::GetProcAddress(h, MAKEINTRESOURCEA(133));
  g_RefreshImmersiveColorPolicyState =
      (Func_RefreshImmersiveColorPolicyState)::GetProcAddress(h, MAKEINTRESOURCEA(104));
  g_SetPreferredAppMode = (Func_SetPreferredAppMode)::GetProcAddress(h, MAKEINTRESOURCEA(135));
  g_FlushMenuThemes = (Func_FlushMenuThemes)::GetProcAddress(h, MAKEINTRESOURCEA(136));
  g_SetWindowCompositionAttribute = (Func_SetWindowCompositionAttribute)::GetProcAddress(
      ::GetModuleHandleW(L"user32.dll"), "SetWindowCompositionAttribute");
}

enum
{
  kZ7_WCA_ACCENT_POLICY = 19,
  kZ7_WCA_USE_DARKMODE_COLORS = 26,
  kZ7_ACCENT_DISABLED = 0,
  kZ7_ACCENT_ENABLE_GRADIENT = 1,
  kZ7_ACCENT_ENABLE_TRANSPARENTGRADIENT = 2,
  kZ7_ACCENT_ENABLE_BLURBEHIND = 3,
  kZ7_ACCENT_ENABLE_ACRYLICBLURBEHIND = 4
};

static const wchar_t * const kRegPath = L"Software\\7-Zip\\FM";
static const wchar_t * const kRegValue = L"Backdrop";

static DWORD GetWindowsBuild()
{
  if (!g_WinBuildLoaded)
  {
    g_WinBuildLoaded = true;
    g_WinBuild = 0;
    RTL_OSVERSIONINFOW vi;
    vi.dwOSVersionInfoSize = sizeof(vi);
    const Func_RtlGetVersion f = Z7_GET_PROC_ADDRESS(
        Func_RtlGetVersion, ::GetModuleHandleW(L"ntdll.dll"), "RtlGetVersion");
    if (f && f(&vi) == 0)
      g_WinBuild = vi.dwBuildNumber;
  }
  return g_WinBuild;
}

bool Backdrop_IsWindows11()
{
  return GetWindowsBuild() >= 22000;
}

static bool ReadSystemDarkTheme()
{
  DWORD value = 1;
  DWORD size = sizeof(value);
  const LONG res = ::RegGetValueW(HKEY_CURRENT_USER,
      L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",
      L"AppsUseLightTheme", RRF_RT_REG_DWORD, NULL, &value, &size);
  if (res != ERROR_SUCCESS)
    return false;
  return value == 0;
}

static void EnsureLoaded()
{
  if (!g_BackdropModeLoaded)
  {
    g_BackdropModeLoaded = true;
    DWORD value = (DWORD)EBackdropMode::Mica;
    DWORD size = sizeof(value);
    const LONG res = ::RegGetValueW(HKEY_CURRENT_USER, kRegPath, kRegValue,
        RRF_RT_REG_DWORD, NULL, &value, &size);
    if (res == ERROR_SUCCESS && value <= (DWORD)EBackdropMode::Tabbed)
      g_BackdropMode = (EBackdropMode)value;
    else
      g_BackdropMode = Backdrop_IsWindows11() ? EBackdropMode::Mica : EBackdropMode::None;
  }
}

EBackdropMode Backdrop_GetMode()
{
  EnsureLoaded();
  return g_BackdropMode;
}

void Backdrop_SetMode(EBackdropMode mode)
{
  EnsureLoaded();
  if ((DWORD)mode > (DWORD)EBackdropMode::Tabbed)
    mode = EBackdropMode::Mica;
  g_BackdropMode = mode;
  DWORD value = (DWORD)mode;
  ::RegSetKeyValueW(HKEY_CURRENT_USER, kRegPath, kRegValue,
      REG_DWORD, &value, sizeof(value));
}

static bool GetDarkTheme()
{
  if (!g_DarkThemeLoaded)
  {
    g_DarkThemeLoaded = true;
    EnsureUxTheme();
    if (g_ShouldAppsUseDarkMode)
      g_DarkTheme = g_ShouldAppsUseDarkMode() != FALSE;
    else
      g_DarkTheme = ReadSystemDarkTheme();
  }
  return g_DarkTheme;
}

// Set the process-wide dark mode preference so that system colors and
// GetSysColor() match the title bar / DWM backdrop we apply below.
// In light mode we explicitly force light, so third-party theme tools that
// force dark system colors cannot turn Win32 text white on a light background.
static void ApplyAppDarkMode(bool dark)
{
  EnsureUxTheme();
  const int mode = dark ? kZ7_PreferredAppMode_AllowDark : kZ7_PreferredAppMode_ForceLight;
  if (g_LastPreferredAppMode != mode)
  {
    g_LastPreferredAppMode = mode;
    if (g_SetPreferredAppMode)
      g_SetPreferredAppMode(mode);
  }
  if (g_RefreshImmersiveColorPolicyState)
    g_RefreshImmersiveColorPolicyState();
  if (g_FlushMenuThemes)
    g_FlushMenuThemes();
}

struct Z7_DarkControlsParam { bool Dark; };

static void ApplyDarkControlsToWindow(HWND hwnd, bool dark);

static BOOL CALLBACK EnumDarkControlsProc(HWND hwnd, LPARAM lParam)
{
  ApplyDarkControlsToWindow(hwnd, ((Z7_DarkControlsParam *)lParam)->Dark);
  return TRUE;
}

static void ApplyDarkControlsToWindow(HWND hwnd, bool dark)
{
  if (!g_ThemePass || !hwnd || !::IsWindow(hwnd))
    return;
  if (g_AllowDarkModeForWindow)
    g_AllowDarkModeForWindow(hwnd, dark);
  ::SetWindowTheme(hwnd, dark ? L"DarkMode_Explorer" : L"Explorer", NULL);
  Z7_DarkControlsParam param = { dark };
  ::EnumChildWindows(hwnd, EnumDarkControlsProc, (LPARAM)&param);
}

static BOOL CALLBACK RefreshChildThemeProc(HWND hwnd, LPARAM /* lParam */)
{
  // Common controls cache their theme at creation time; WM_THEMECHANGED
  // forces them to reload the dark/light visual style.
  ::SendMessageW(hwnd, WM_THEMECHANGED, 0, 0);
  return TRUE;
}

static void ApplyDarkTitleBar(CBackdropDwm &dwm, HWND hwnd)
{
  const BOOL dark = GetDarkTheme() ? TRUE : FALSE;
  dwm.DwmSetWindowAttribute(
      #ifndef DWMWA_USE_IMMERSIVE_DARK_MODE
      20
      #else
      DWMWA_USE_IMMERSIVE_DARK_MODE
      #endif
      , &dark, sizeof(dark));
  dwm.DwmSetWindowAttribute(DWMWA_USE_IMMERSIVE_DARK_MODE_BEFORE_20H1, &dark, sizeof(dark));
  // Windows 10 1903+ uses WCA_USEDARKMODECOLORS for the menu bar and
  // non-client dark colors in addition to DWMWA_USE_IMMERSIVE_DARK_MODE.
  if (g_ThemePass && g_SetWindowCompositionAttribute)
  {
    Z7_WINDOWCOMPOSITIONATTRIBDATA data;
    data.Attrib = kZ7_WCA_USE_DARKMODE_COLORS;
    data.pvData = (PVOID)&dark;
    data.cbData = sizeof(dark);
    g_SetWindowCompositionAttribute(hwnd, &data);
    if (g_FlushMenuThemes)
      g_FlushMenuThemes();
    ::DrawMenuBar(hwnd);
  }
  (void)hwnd;
}

static void SetCompositionAccent(HWND hwnd, bool enable, bool acrylic)
{
  const Func_SetWindowCompositionAttribute f = Z7_GET_PROC_ADDRESS(
      Func_SetWindowCompositionAttribute, ::GetModuleHandleW(L"user32.dll"),
      "SetWindowCompositionAttribute");
  if (!f)
    return;
  Z7_ACCENT_POLICY policy;
  policy.AccentState = enable
      ? (acrylic ? kZ7_ACCENT_ENABLE_ACRYLICBLURBEHIND : kZ7_ACCENT_ENABLE_BLURBEHIND)
      : kZ7_ACCENT_DISABLED;
  policy.AccentFlags = enable ? 2 : 0;
  // 0xAABBGGRR - dark translucent tint
  policy.GradientColor = GetDarkTheme() ? 0x99202020u : 0x99F3F3F3u;
  policy.AnimationId = 0;
  Z7_WINDOWCOMPOSITIONATTRIBDATA data;
  data.Attrib = kZ7_WCA_ACCENT_POLICY;
  data.pvData = &policy;
  data.cbData = sizeof(policy);
  f(hwnd, &data);
}

static void ApplyBackdrop(HWND hwnd, EBackdropMode mode, bool isDialog)
{
  Z7_RefreshGuard guard;
  if (!guard.IsActive() || !hwnd || !::IsWindow(hwnd))
    return;

  const bool dark = GetDarkTheme();
  g_ThemePass = dark || g_DarkThemeApplied;
  if (g_ThemePass)
    ApplyAppDarkMode(dark);
  ApplyDarkControlsToWindow(hwnd, dark);
  g_DarkThemeApplied = dark;

  CBackdropDwm dwm(hwnd);
  ApplyDarkTitleBar(dwm, hwnd);

  const DWORD build = GetWindowsBuild();
  const bool win11 = build >= 22000;
  const bool win11_22h2 = build >= 22621;

  int backdrop = DWMSBT_NONE;
  switch (mode)
  {
    case EBackdropMode::Mica:    backdrop = DWMSBT_MAINWINDOW; break;
    case EBackdropMode::Acrylic: backdrop = DWMSBT_TRANSIENTWINDOW; break;
    case EBackdropMode::Tabbed:  backdrop = DWMSBT_TABBEDWINDOW; break;
    default:                     backdrop = DWMSBT_NONE; break;
  }

  if (win11_22h2)
  {
    dwm.DwmSetWindowAttribute(DWMWA_SYSTEMBACKDROP_TYPE, &backdrop, sizeof(backdrop));
    if (!isDialog)
    {
      const int corner = (mode == EBackdropMode::None) ? DWMWCP_DEFAULT : DWMWCP_ROUND;
      dwm.DwmSetWindowAttribute(DWMWA_WINDOW_CORNER_PREFERENCE, &corner, sizeof(corner));
    }
  }
  else if (win11)
  {
    // Windows 11 21H2: Mica was exposed through an undocumented attribute.
    BOOL mica = (mode == EBackdropMode::Mica || mode == EBackdropMode::Tabbed) ? TRUE : FALSE;
    dwm.DwmSetWindowAttribute(DWMWA_MICA_EFFECT, &mica, sizeof(mica));
    if (mode == EBackdropMode::Acrylic)
      SetCompositionAccent(hwnd, true, true);
    else
      SetCompositionAccent(hwnd, false, false);
  }
  else if (!isDialog)
  {
    // Windows 10: Acrylic via SetWindowCompositionAttribute.
    SetCompositionAccent(hwnd, mode == EBackdropMode::Acrylic || mode == EBackdropMode::Mica, true);
  }

  // Keep the client area opaque so native Win32 controls keep their system
  // text/background contrast; Mica / Acrylic / Tabbed are painted by DWM
  // through DWMWA_SYSTEMBACKDROP_TYPE in the frame and title bar.
  if (!isDialog)
  {
    MARGINS margins = { 0, 0, 0, 0 };
    dwm.DwmExtendFrameIntoClientArea(&margins);
  }

  ::EnumChildWindows(hwnd, RefreshChildThemeProc, 0);
  ::RedrawWindow(hwnd, NULL, NULL,
      RDW_INVALIDATE | RDW_ERASE | RDW_FRAME | RDW_ALLCHILDREN);
}

void Backdrop_ApplyToWindow(HWND hwnd)
{
  ApplyBackdrop(hwnd, Backdrop_GetMode(), false);
}

void Backdrop_ApplyToWindow(HWND hwnd, EBackdropMode mode)
{
  ApplyBackdrop(hwnd, mode, false);
}

void Backdrop_ApplyToDialog(HWND hwnd)
{
  Z7_RefreshGuard guard;
  if (!guard.IsActive() || !hwnd || !::IsWindow(hwnd))
    return;
  // Property pages are child dialogs: they have no DWM title bar, but their
  // child controls still need the dark theme applied.
  const bool dark = GetDarkTheme();
  g_ThemePass = dark || g_DarkThemeApplied;
  if (g_ThemePass)
    ApplyAppDarkMode(dark);
  ApplyDarkControlsToWindow(hwnd, dark);
  g_DarkThemeApplied = dark;
  if (::GetWindowLongPtrW(hwnd, GWL_STYLE) & WS_CHILD)
    return;
  ApplyBackdrop(hwnd, Backdrop_GetMode(), true);
}

struct Z7_EnumTopParam { EBackdropMode Mode; };

static BOOL CALLBACK EnumProcessTopWindowProc(HWND hwnd, LPARAM lParam)
{
  DWORD pid = 0;
  ::GetWindowThreadProcessId(hwnd, &pid);
  if (pid != ::GetCurrentProcessId())
    return TRUE;
  if (!::IsWindowVisible(hwnd))
    return TRUE;
  wchar_t cls[64];
  ::GetClassNameW(hwnd, cls, 64);
  if (::lstrcmpW(cls, L"#32770") == 0)
    Backdrop_ApplyToDialog(hwnd);
  else
    ApplyBackdrop(hwnd, ((Z7_EnumTopParam *)lParam)->Mode, false);
  return TRUE;
}

void Backdrop_OnWindowCreate(HWND hwnd)
{
  EnsureUxTheme();
  const bool dark = GetDarkTheme();
  g_ThemePass = dark || g_DarkThemeApplied;
  if (g_ThemePass)
    ApplyAppDarkMode(dark);
  if (g_ThemePass && hwnd && ::IsWindow(hwnd))
  {
    if (g_AllowDarkModeForWindow)
      g_AllowDarkModeForWindow(hwnd, dark);
    ::SetWindowTheme(hwnd, dark ? L"DarkMode_Explorer" : L"Explorer", NULL);
  }
  g_DarkThemeApplied = dark;
}

void Backdrop_OnSettingChange(LPARAM lParam)
{
  EnsureUxTheme();
  g_DarkThemeLoaded = false;
  if (g_RefreshImmersiveColorPolicyState && lParam &&
      ::lstrcmpW((const wchar_t *)lParam, L"ImmersiveColorSet") == 0)
    g_RefreshImmersiveColorPolicyState();
}

void Backdrop_RefreshTheme(HWND /* hwnd */)
{
  Z7_RefreshGuard guard;
  if (!guard.IsActive())
    return;
  g_DarkThemeLoaded = false;
  g_WinBuildLoaded = false;
  Z7_EnumTopParam param = { Backdrop_GetMode() };
  ::EnumWindows(EnumProcessTopWindowProc, (LPARAM)&param);
}

void Backdrop_RefreshDialog(HWND hwnd)
{
  Z7_RefreshGuard guard;
  if (!guard.IsActive())
    return;
  g_DarkThemeLoaded = false;
  g_WinBuildLoaded = false;
  if (hwnd && ::IsWindow(hwnd))
    Backdrop_ApplyToDialog(hwnd);
}

bool Backdrop_ClientIsTransparent(HWND hwnd)
{
  return hwnd && Backdrop_GetMode() != EBackdropMode::None;
}
