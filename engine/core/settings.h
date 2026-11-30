#pragma once
#include <windows.h>

#include <string>
#include <string_view>
#include <vector>

namespace wincust {

// One registry value the app is allowed to change. The UI only ever sends ids.
struct SettingDef {
    std::string id;
    std::wstring subkey;  // under HKCU
    std::wstring name;
    DWORD min;
    DWORD max;
};

const std::vector<SettingDef>& settingDefs();
const SettingDef* findSetting(std::string_view id);
bool isValid(const SettingDef& def, DWORD value);

}  // namespace wincust
