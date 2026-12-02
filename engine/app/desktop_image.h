#pragma once
#include <filesystem>
#include <nlohmann/json.hpp>
#include <optional>
#include <string>

namespace wincust {

// Checks that the file is a picture WinCust accepts and copies it into its own folder, so the wallpaper
// survives the original being moved. Returns the copy, or nullopt.
std::optional<std::wstring> prepareWallpaper(const std::filesystem::path& dataDir, const std::wstring& path);

// Writes a small copy of the current wallpaper to <dataDir>\preview\desktop.jpg for the window.
nlohmann::json writeDesktopPreview(const std::filesystem::path& dataDir);

// A wallpaper inside Windows' own theme folder is copied out first: Windows overwrites it on every change.
std::wstring stableWallpaperPath(const std::filesystem::path& dataDir, const std::wstring& current);

}  // namespace wincust
