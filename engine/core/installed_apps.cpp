#include "installed_apps.h"

#include <algorithm>

#include "text.h"

namespace wincust {

namespace {

struct KnownApp {
    const char* id;
    const char* name;
    const wchar_t* display;  // DisplayName: equal to this, or this followed by a space
    const wchar_t* package;  // Store package name, if any
};

constexpr KnownApp kKnown[] = {
    {"windhawk", "Windhawk", L"Windhawk", nullptr},
    {"rainmeter", "Rainmeter", L"Rainmeter", nullptr},
    {"translucenttb", "TranslucentTB", L"TranslucentTB", L"28017CharlesMilette.TranslucentTB"},
    {"wallpaperengine", "Wallpaper Engine", L"Wallpaper Engine", nullptr},
    {"explorerpatcher", "ExplorerPatcher", L"ExplorerPatcher", nullptr},
    {"startallback", "StartAllBack", L"StartAllBack", nullptr},
    {"nilesoftshell", "Nilesoft Shell", L"Nilesoft Shell", nullptr},
};

bool matches(const std::wstring& display, const wchar_t* known) {
    return display == known || display.starts_with(std::wstring(known) + L" ");
}

std::vector<std::wstring> subkeys(HKEY root, const std::wstring& path) {
    std::vector<std::wstring> names;
    HKEY key = nullptr;
    if (RegOpenKeyExW(root, path.c_str(), 0, KEY_ENUMERATE_SUB_KEYS, &key) != ERROR_SUCCESS) return names;
    wchar_t name[256];
    for (DWORD i = 0;; ++i) {
        DWORD length = ARRAYSIZE(name);
        const LSTATUS status = RegEnumKeyExW(key, i, name, &length, nullptr, nullptr, nullptr, nullptr);
        if (status == ERROR_MORE_DATA) continue;
        if (status != ERROR_SUCCESS) break;
        names.emplace_back(name, length);
    }
    RegCloseKey(key);
    return names;
}

void add(std::vector<InstalledApp>& apps, InstalledApp app) {
    const auto same = [&](const InstalledApp& other) { return other.id == app.id; };
    if (std::none_of(apps.begin(), apps.end(), same)) apps.push_back(std::move(app));
}

}  // namespace

AppSources AppSources::windows() {
    return {{{HKEY_LOCAL_MACHINE, LR"(SOFTWARE\Microsoft\Windows\CurrentVersion\Uninstall)"},
             {HKEY_LOCAL_MACHINE, LR"(SOFTWARE\WOW6432Node\Microsoft\Windows\CurrentVersion\Uninstall)"}},
            {HKEY_CURRENT_USER,
             LR"(Software\Classes\Local Settings\Software\Microsoft\Windows\CurrentVersion\AppModel\Repository\Packages)"}};
}

std::vector<InstalledApp> findApps(const AppSources& sources) {
    std::vector<InstalledApp> apps;
    for (const auto& [root, path] : sources.uninstallKeys) {
        for (const std::wstring& name : subkeys(root, path)) {
            const std::wstring key = path + L"\\" + name;
            const std::wstring display = readRegText(root, key.c_str(), L"DisplayName");
            const std::wstring uninstall = readRegText(root, key.c_str(), L"UninstallString");
            if (display.empty() || uninstall.empty()) continue;
            for (const KnownApp& known : kKnown) {
                if (!matches(display, known.display)) continue;
                add(apps, {known.id, known.name, toUtf8(readRegText(root, key.c_str(), L"DisplayVersion")), false, false,
                           uninstall});
            }
        }
    }
    for (const std::wstring& package : subkeys(sources.storePackages.first, sources.storePackages.second)) {
        for (const KnownApp& known : kKnown) {
            if (!known.package || !package.starts_with(std::wstring(known.package) + L"_")) continue;
            const size_t start = wcslen(known.package) + 1;
            const size_t end = package.find(L'_', start);
            const std::wstring version = end == std::wstring::npos ? std::wstring() : package.substr(start, end - start);
            add(apps, {known.id, known.name, toUtf8(version), false, true, {}});
        }
    }
    return apps;
}

nlohmann::json toJson(const std::vector<InstalledApp>& apps) {
    nlohmann::json list = nlohmann::json::array();
    for (const InstalledApp& app : apps) {
        list.push_back({{"id", app.id}, {"name", app.name}, {"version", app.version}, {"replaced", app.replaced}});
    }
    return list;
}

std::optional<UninstallCommand> parseUninstall(const std::wstring& text,
                                               const std::function<bool(const std::wstring&)>& fileExists) {
    std::wstring exe;
    std::wstring rest;
    if (text.starts_with(L'"')) {
        const size_t close = text.find(L'"', 1);
        if (close == std::wstring::npos) return std::nullopt;
        exe = text.substr(1, close - 1);
        rest = text.substr(close + 1);
    } else {
        // Unquoted paths may contain spaces, so the first ".exe" that ends a word and exists wins.
        std::wstring lower = text;
        std::transform(lower.begin(), lower.end(), lower.begin(), [](wchar_t c) { return static_cast<wchar_t>(towlower(c)); });
        for (size_t at = lower.find(L".exe"); at != std::wstring::npos; at = lower.find(L".exe", at + 1)) {
            const size_t end = at + 4;
            if (end != text.size() && text[end] != L' ') continue;
            if (!fileExists(text.substr(0, end))) continue;
            exe = text.substr(0, end);
            rest = text.substr(end);
            break;
        }
    }

    const bool drivePath = exe.size() > 3 && iswalpha(exe[0]) && exe[1] == L':' && exe[2] == L'\\';
    const bool isExe = exe.size() > 4 && _wcsicmp(exe.c_str() + exe.size() - 4, L".exe") == 0;
    if (!drivePath || !isExe || exe.find(L"..") != std::wstring::npos || !fileExists(exe)) return std::nullopt;

    const size_t start = rest.find_first_not_of(L' ');
    return UninstallCommand{exe, start == std::wstring::npos ? std::wstring() : rest.substr(start)};
}

}  // namespace wincust
