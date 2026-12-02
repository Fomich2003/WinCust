#include "wallpaper_apps.h"

#include <windows.h>

#include "text.h"

namespace wincust {

namespace {

std::vector<std::wstring> subkeyNames(HKEY root, const std::wstring& path) {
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

// "Publisher.Name_Version_Arch__Id" -> "Publisher.Name"
std::wstring packageName(const std::wstring& full) {
    return full.substr(0, full.find(L'_'));
}

}  // namespace

std::vector<WallpaperApp> findWallpaperApps(const AppSources& sources) {
    WallpaperApp engine{"wallpaperengine", "Wallpaper Engine", false, {}, {}, "wallpaper-engine-get"};
    WallpaperApp lively{"lively", "Lively Wallpaper", false, {}, {}, "lively-get"};

    for (const auto& [root, path] : sources.uninstallKeys) {
        for (const std::wstring& name : subkeyNames(root, path)) {
            const std::wstring key = path + L"\\" + name;
            const std::wstring display = readRegText(root, key.c_str(), L"DisplayName");
            if (display == L"Wallpaper Engine") engine.installed = true;
            // Installers write "Lively Wallpaper" with or without a version after it.
            const bool isLively = display == L"Lively Wallpaper" || display.starts_with(L"Lively Wallpaper version") ||
                                  (display.starts_with(L"Lively Wallpaper ") && display.size() > 17 && iswdigit(display[17]));
            if (isLively) {
                std::wstring folder = readRegText(root, key.c_str(), L"InstallLocation");
                if (!folder.empty()) {
                    if (folder.back() != L'\\') folder += L'\\';
                    lively.exe = folder + L"Lively.exe";
                    lively.installed = true;
                }
            }
        }
    }
    for (const std::wstring& full : subkeyNames(sources.storePackages.first, sources.storePackages.second)) {
        const std::wstring name = packageName(full);
        // The Store package of Lively is "<publisher id>.LivelyWallpaper".
        if (name.size() > 16 && name.ends_with(L".LivelyWallpaper")) {
            lively.package = name;
            lively.installed = true;
        }
    }
    return {engine, lively};
}

nlohmann::json toJson(const std::vector<WallpaperApp>& apps) {
    nlohmann::json list = nlohmann::json::array();
    for (const WallpaperApp& app : apps) {
        list.push_back({{"id", app.id}, {"name", app.name}, {"installed", app.installed}, {"getLink", app.getLink}});
    }
    return list;
}

}  // namespace wincust
