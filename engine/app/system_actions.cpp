#include "system_actions.h"

#include <windows.h>
#include <objbase.h>
#include <shellapi.h>

#include <memory>

#include "installed_apps.h"

namespace wincust {

namespace {

struct Launch {
    std::wstring verb;
    std::wstring file;
    std::wstring args;
};

// Started on a pool thread: a UAC prompt must not hold up the rollback countdown.
void CALLBACK launchNow(PTP_CALLBACK_INSTANCE instance, void* context) {
    CallbackMayRunLong(instance);
    const std::unique_ptr<Launch> launch(static_cast<Launch*>(context));
    const HRESULT com = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
    ShellExecuteW(nullptr, launch->verb.c_str(), launch->file.c_str(),
                  launch->args.empty() ? nullptr : launch->args.c_str(), nullptr, SW_SHOWNORMAL);
    if (SUCCEEDED(com)) CoUninitialize();
}

bool launchAsync(Launch launch) {
    auto context = std::make_unique<Launch>(std::move(launch));
    if (!TrySubmitThreadpoolCallback(launchNow, context.get(), nullptr)) return false;
    context.release();
    return true;
}

bool fileExists(const std::wstring& path) {
    const DWORD attributes = GetFileAttributesW(path.c_str());
    return attributes != INVALID_FILE_ATTRIBUTES && !(attributes & FILE_ATTRIBUTE_DIRECTORY);
}

}  // namespace

bool startUninstaller(const std::string& appId) {
    for (const InstalledApp& app : findApps(AppSources::windows())) {
        if (app.id != appId) continue;
        if (app.store) return launchAsync({L"open", L"ms-settings:appsfeatures", L""});
        const auto command = parseUninstall(app.uninstall, fileExists);
        return command && launchAsync({L"open", command->exe, command->args});
    }
    return false;
}

bool restartToFirmware() {
    FIRMWARE_TYPE firmware = FirmwareTypeUnknown;
    if (!GetFirmwareType(&firmware) || firmware != FirmwareTypeUefi) return false;
    wchar_t system[MAX_PATH];
    const UINT length = GetSystemDirectoryW(system, MAX_PATH);
    if (length == 0 || length >= MAX_PATH) return false;
    // Without /f: programs with unsaved work can still stop the restart.
    return launchAsync({L"runas", std::wstring(system) + LR"(\shutdown.exe)", L"/r /fw /t 0"});
}

}  // namespace wincust
