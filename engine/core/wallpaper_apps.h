#pragma once
#include <nlohmann/json.hpp>
#include <string>
#include <vector>

#include "installed_apps.h"

namespace wincust {

// Apps that put live wallpapers on the desktop. WinCust finds and opens them; they do the wallpapers.
struct WallpaperApp {
    std::string id;         // "wallpaperengine", "lively"
    std::string name;
    bool installed = false;
    std::wstring exe;       // desktop version: program to start
    std::wstring package;   // Store version: package name
    std::string getLink;    // where to get it, an id for openLink
};

std::vector<WallpaperApp> findWallpaperApps(const AppSources& sources);
nlohmann::json toJson(const std::vector<WallpaperApp>& apps);

}  // namespace wincust
