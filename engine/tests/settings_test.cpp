#include <doctest/doctest.h>

#include <set>

#include "settings.h"

using namespace wincust;

TEST_CASE("taskbar alignment is allowed with range 0..1") {
    const SettingDef* d = findSetting("taskbar.alignment");
    REQUIRE(d != nullptr);
    CHECK(d->name == L"TaskbarAl");
    CHECK(d->min == 0);
    CHECK(d->max == 1);
}

TEST_CASE("unknown ids and registry paths are rejected") {
    CHECK(findSetting(R"(HKLM\anything)") == nullptr);
    CHECK(findSetting("") == nullptr);
    CHECK(findSetting("taskbar.alignment ") == nullptr);
}

TEST_CASE("values outside the range are rejected") {
    const SettingDef* alignment = findSetting("taskbar.alignment");
    const SettingDef* search = findSetting("taskbar.search");
    REQUIRE(alignment != nullptr);
    REQUIRE(search != nullptr);
    CHECK(isValid(*alignment, 1));
    CHECK_FALSE(isValid(*alignment, 2));
    CHECK(isValid(*search, 3));
    CHECK_FALSE(isValid(*search, 4));
}

TEST_CASE("the allowlist holds exactly the approved settings") {
    std::set<std::string> ids;
    for (const SettingDef& d : settingDefs()) ids.insert(d.id);
    CHECK(ids.size() == settingDefs().size());
    CHECK(ids == std::set<std::string>{"theme.apps", "theme.system", "theme.transparency",
                                       "theme.accentOnTaskbar", "taskbar.alignment", "taskbar.seconds",
                                       "taskbar.taskView", "taskbar.search", "taskbar.combine",
                                       "taskbar.badges", "taskbar.flashing", "taskbar.desktopCorner", "start.layout",
                                       "start.recommendations", "start.recentItems", "start.recentApps",
                                       "start.allPins", "explorer.hideExtensions", "explorer.hidden",
                                       "explorer.openTo", "explorer.compact", "explorer.checkBoxes",
                                       "theme.accentOnTitles", "game.mode", "power.acMode", "anim.client",
                                       "anim.minimize", "anim.menu", "visual.shadow", "visual.dragFull",
                                       "desktop.wallpaper"});
}

TEST_CASE("every setting lives under the current user's Windows settings") {
    for (const SettingDef& d : settingDefs()) {
        if (d.kind != SettingKind::Registry) {
            CHECK(d.subkey.empty());
            CHECK(d.name.empty());
            continue;
        }
        const bool known = d.subkey.starts_with(LR"(Software\Microsoft\Windows\CurrentVersion\)") ||
                           d.subkey == LR"(Software\Microsoft\Windows\DWM)" ||
                           d.subkey == LR"(Software\Microsoft\GameBar)";
        CHECK(known);
        CHECK_FALSE(d.subkey.starts_with(LR"(Software\Microsoft\Windows\CurrentVersion\Run)"));
        CHECK_FALSE(d.subkey.starts_with(LR"(Software\Microsoft\Windows\CurrentVersion\Policies)"));
        CHECK_FALSE(d.name.empty());
        CHECK(d.min <= d.max);
    }
}

TEST_CASE("every registry setting lives under HKCU Software") {
    for (const SettingDef& def : settingDefs()) {
        INFO(def.id);
        if (def.kind == SettingKind::Registry) {
            CHECK(def.subkey.starts_with(L"Software\\"));
            CHECK(def.subkey.find(L"..") == std::wstring::npos);
        } else {
            CHECK(def.subkey.empty());
        }
    }
}
