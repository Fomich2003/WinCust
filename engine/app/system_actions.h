#pragma once
#include <string>

namespace wincust {

// Opens the app's own uninstaller, or the Windows app list for Store apps. False when the app is not installed
// or its uninstaller cannot be trusted. Never waits for the user.
bool startUninstaller(const std::string& appId);

// Asks Windows (UAC) to restart into the firmware setup. False on PCs without UEFI.
bool restartToFirmware();

}  // namespace wincust
