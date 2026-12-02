#include "settings.h"

#include <algorithm>

namespace wincust {

namespace {

constexpr wchar_t kPersonalize[] = LR"(Software\Microsoft\Windows\CurrentVersion\Themes\Personalize)";
constexpr wchar_t kAdvanced[] = LR"(Software\Microsoft\Windows\CurrentVersion\Explorer\Advanced)";
constexpr wchar_t kStart[] = LR"(Software\Microsoft\Windows\CurrentVersion\Start)";
constexpr wchar_t kDwm[] = LR"(Software\Microsoft\Windows\DWM)";
constexpr wchar_t kGameBar[] = LR"(Software\Microsoft\GameBar)";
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
        {"taskbar.combine", kAdvanced, L"TaskbarGlomLevel", 0, 2},
        {"taskbar.badges", kAdvanced, L"TaskbarBadges", 0, 1},
        {"taskbar.flashing", kAdvanced, L"TaskbarFlashing", 0, 1},
        {"taskbar.desktopCorner", kAdvanced, L"TaskbarSd", 0, 1},
        {"start.layout", kAdvanced, L"Start_Layout", 0, 2},
        {"start.recommendations", kAdvanced, L"Start_IrisRecommendations", 0, 1},
        {"start.recentItems", kAdvanced, L"Start_TrackDocs", 0, 1},
        {"start.recentApps", kStart, L"ShowRecentList", 0, 1},
        {"start.allPins", kStart, L"ShowAllPinsList", 0, 1},
        {"explorer.hideExtensions", kAdvanced, L"HideFileExt", 0, 1},
        {"explorer.hidden", kAdvanced, L"Hidden", 1, 2},
        {"explorer.openTo", kAdvanced, L"LaunchTo", 1, 2},
        {"explorer.compact", kAdvanced, L"UseCompactMode", 0, 1},
        {"explorer.checkBoxes", kAdvanced, L"AutoCheckSelect", 0, 1},
        {"theme.accentOnTitles", kDwm, L"ColorPrevalence", 0, 1},
        {"game.mode", kGameBar, L"AutoGameModeEnabled", 0, 1},
        {"power.acMode", L"", L"", 0, 2, SettingKind::PowerMode},
        {"anim.client", L"", L"", 0, 1, SettingKind::ClientAnimation},
        {"anim.minimize", L"", L"", 0, 1, SettingKind::MinimizeAnimation},
        {"anim.menu", L"", L"", 0, 1, SettingKind::MenuAnimation},
        {"visual.shadow", L"", L"", 0, 1, SettingKind::WindowShadow},
        {"visual.dragFull", L"", L"", 0, 1, SettingKind::DragFull},
        // min > max: no number is ever valid, so "apply" cannot touch it.
        {"desktop.wallpaper", L"", L"", 1, 0, SettingKind::Wallpaper},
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
