#pragma once
#include <windows.h>

#include <functional>
#include <nlohmann/json.hpp>
#include <optional>
#include <string>
#include <vector>

namespace wincust {

struct InstalledApp {
    std::string id;
    std::string name;
    std::string version;
    bool replaced = false;      // WinCust already does what this app does
    bool store = false;         // removed through Windows settings
    std::wstring uninstall;     // never leaves the engine
};

struct UninstallCommand {
    std::wstring exe;
    std::wstring args;
};

struct AppSources {
    // Uninstall keys. Only machine-wide ones: entries a normal program can write must not name what we start.
    std::vector<std::pair<HKEY, std::wstring>> uninstallKeys;
    std::pair<HKEY, std::wstring> storePackages;

    static AppSources windows();
};

std::vector<InstalledApp> findApps(const AppSources& sources);
nlohmann::json toJson(const std::vector<InstalledApp>& apps);

// Splits an uninstall string into program and arguments. Only an existing .exe with an absolute local path counts.
std::optional<UninstallCommand> parseUninstall(const std::wstring& text,
                                               const std::function<bool(const std::wstring&)>& fileExists);

}  // namespace wincust
