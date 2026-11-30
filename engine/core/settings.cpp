#include "settings.h"

#include <algorithm>

namespace wincust {

namespace {

constexpr wchar_t kPersonalize[] = LR"(Software\Microsoft\Windows\CurrentVersion\Themes\Personalize)";
constexpr wchar_t kAdvanced[] = LR"(Software\Microsoft\Windows\CurrentVersion\Explorer\Advanced)";
constexpr wchar_t kSearch[] = LR"(Software\Microsoft\Windows\CurrentVersion\Search)";

}  // namespace

const std::vector<SettingDef>& settingDefs() {
    static const std::vector<SettingDef> defs = {
        {"theme.apps", kPersonalize, L"AppsUseLightTheme", 0, 1},
        {"theme.system", kPersonalize, L"SystemUsesLightTheme", 0, 1},
        {"theme.transparency", kPersonalize, L"EnableTransparency", 0, 1},
        {"theme.accentOnTaskbar", kPersonalize, L"ColorPrevalence", 0, 1},
        {"taskbar.alignment", kAdvanced, L"TaskbarAl", 0, 1},
        {"taskbar.seconds", kAdvanced, L"ShowSecondsInSystemClock", 0, 1},
        {"taskbar.taskView", kAdvanced, L"ShowTaskViewButton", 0, 1},
        {"taskbar.search", kSearch, L"SearchboxTaskbarMode", 0, 3},
    };
    return defs;
}

const SettingDef* findSetting(std::string_view id) {
    const auto& defs = settingDefs();
    const auto it = std::find_if(defs.begin(), defs.end(), [id](const SettingDef& d) { return d.id == id; });
    return it == defs.end() ? nullptr : &*it;
}

bool isValid(const SettingDef& def, DWORD value) {
    return value >= def.min && value <= def.max;
}

}  // namespace wincust
