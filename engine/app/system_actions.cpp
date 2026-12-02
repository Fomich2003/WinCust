#include "system_actions.h"

#include <windows.h>
#include <objbase.h>
#include <shellapi.h>

#include <memory>

#include "installed_apps.h"
#include "wallpaper_apps.h"

#include <winrt/Windows.ApplicationModel.Core.h>
#include <winrt/Windows.Foundation.Collections.h>
#include <winrt/Windows.Management.Deployment.h>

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

namespace {

struct PackageLaunch {
    std::wstring name;
};

// Store apps are started through Windows, by package name. Runs on a pool thread.
void CALLBACK launchPackageNow(PTP_CALLBACK_INSTANCE instance, void* context) {
    CallbackMayRunLong(instance);
    const std::unique_ptr<PackageLaunch> launch(static_cast<PackageLaunch*>(context));
    const HRESULT com = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    try {
        winrt::Windows::Management::Deployment::PackageManager manager;
        for (const auto& package : manager.FindPackagesForUser(L"")) {
            if (std::wstring_view(package.Id().Name()) != launch->name) continue;
            const auto entries = package.GetAppListEntriesAsync().get();
            if (entries.Size() > 0) entries.GetAt(0).LaunchAsync().get();
            break;
        }
    } catch (const winrt::hresult_error&) {
        // The app went away meanwhile; nothing to do.
    }
    if (SUCCEEDED(com)) CoUninitialize();
}

}  // namespace

bool openWallpaperApp(const std::string& appId) {
    for (const WallpaperApp& app : findWallpaperApps(AppSources::windows())) {
        if (app.id != appId || !app.installed) continue;
        if (app.id == "wallpaperengine") return launchAsync({L"open", L"steam://rungameid/431960", L""});
        if (!app.exe.empty() && fileExists(app.exe)) return launchAsync({L"open", app.exe, L""});
        if (!app.package.empty()) {
            auto context = std::make_unique<PackageLaunch>(PackageLaunch{app.package});
            if (!TrySubmitThreadpoolCallback(launchPackageNow, context.get(), nullptr)) return false;
            context.release();
            return true;
        }
    }
    return false;
}

bool openLink(const std::string& linkId) {
    static const std::pair<const char*, const wchar_t*> kLinks[] = {
        {"lively-get", L"ms-windows-store://pdp/?productid=9NTM2QC6QWS7"},
        {"wallpaper-engine-get", L"https://store.steampowered.com/app/431960/"},
        {"windows-wallpaper", L"ms-settings:personalization-background"},
    };
    for (const auto& [id, target] : kLinks) {
        if (linkId == id) return launchAsync({L"open", target, L""});
    }
    if (linkId == "system-protection") {
        // Full path: a copy of this tool next to WinCust must never be the one that runs.
        wchar_t system[MAX_PATH] = L"";
        const UINT length = GetSystemDirectoryW(system, MAX_PATH);
        if (length == 0 || length >= MAX_PATH) return false;
        return launchAsync({L"open", std::wstring(system) + L"\\SystemPropertiesProtection.exe", L""});
    }
    return false;
}

bool openTarget(const std::wstring& target) {
    const bool allowed = target.starts_with(L"https://") || target.starts_with(L"http://") ||
                         target.starts_with(L"spotify:search:");
    return allowed && target.size() < 2048 && launchAsync({L"open", target, L""});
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
