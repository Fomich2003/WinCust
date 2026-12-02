#pragma once
#include <windows.h>

#include <string>
#include <string_view>
#include <vector>

namespace wincust {

enum class SettingKind {
    Registry,
    PowerMode,  // while plugged in: 0 balanced, 1 best performance, 2 best efficiency
    ClientAnimation,
    MinimizeAnimation,
    MenuAnimation,
    WindowShadow,
    DragFull,
    Wallpaper,  // text: the picture file; set only through setWallpaper
};

// One setting the app is allowed to change. The UI only ever sends ids.
struct SettingDef {
    std::string id;
    std::wstring subkey;  // under HKCU; empty for the other kinds
    std::wstring name;
    DWORD min;
    DWORD max;
    SettingKind kind = SettingKind::Registry;
};

const std::vector<SettingDef>& settingDefs();
const SettingDef* findSetting(std::string_view id);
bool isValid(const SettingDef& def, DWORD value);

}  // namespace wincust
