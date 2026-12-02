#pragma once
#include <string>

namespace wincust {

// Opens the app's own uninstaller, or the Windows app list for Store apps. False when the app is not installed
// or its uninstaller cannot be trusted. Never waits for the user.
bool startUninstaller(const std::string& appId);

// Starts Wallpaper Engine or Lively Wallpaper if it is installed.
bool openWallpaperApp(const std::string& appId);

// Opens one of a fixed list of pages ("lively-get", "wallpaper-engine-get", "windows-wallpaper"). Nothing else.
bool openLink(const std::string& linkId);

// Opens an https, http or spotify: link with the default program. Anything else is refused.
bool openTarget(const std::wstring& target);

// Asks Windows (UAC) to restart into the firmware setup. False on PCs without UEFI.
bool restartToFirmware();

}  // namespace wincust
