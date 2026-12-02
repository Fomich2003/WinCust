#include <windows.h>

#include <doctest/doctest.h>

#include "test_env.h"
#include "wallpaper_apps.h"

using namespace wincust;

namespace {

struct Fixture {
    TestEnv env;
    AppSources sources{{{HKEY_CURRENT_USER, env.prefix + L"Uninstall"}}, {HKEY_CURRENT_USER, env.prefix + L"Packages"}};

    void entry(const wchar_t* key, const wchar_t* name, const wchar_t* location) {
        const std::wstring path = env.prefix + LR"(Uninstall\)" + key;
        const auto set = [&](const wchar_t* value, const wchar_t* text) {
            RegSetKeyValueW(HKEY_CURRENT_USER, path.c_str(), value, REG_SZ, text,
                            static_cast<DWORD>((wcslen(text) + 1) * sizeof(wchar_t)));
        };
        set(L"DisplayName", name);
        set(L"UninstallString", LR"(C:\x\u.exe)");
        if (location) set(L"InstallLocation", location);
    }
    void package(const std::wstring& name) {
        HKEY key = nullptr;
        RegCreateKeyW(HKEY_CURRENT_USER, (env.prefix + LR"(Packages\)" + name).c_str(), &key);
        RegCloseKey(key);
    }
    const WallpaperApp& app(const std::vector<WallpaperApp>& apps, const std::string& id) {
        for (const auto& a : apps) {
            if (a.id == id) return a;
        }
        FAIL("missing " << id);
        return apps.front();
    }
};

}  // namespace

TEST_CASE("both apps are always listed, installed or not, with a place to get them") {
    Fixture f;
    const auto apps = findWallpaperApps(f.sources);
    REQUIRE(apps.size() == 2);
    CHECK_FALSE(f.app(apps, "wallpaperengine").installed);
    CHECK_FALSE(f.app(apps, "lively").installed);
    CHECK(f.app(apps, "lively").getLink == "lively-get");
    CHECK(f.app(apps, "wallpaperengine").getLink == "wallpaper-engine-get");
}

TEST_CASE("Wallpaper Engine from Steam is found") {
    Fixture f;
    f.entry(L"Steam App 431960", L"Wallpaper Engine", LR"(C:\Steam\steamapps\common\wallpaper_engine)");
    CHECK(f.app(findWallpaperApps(f.sources), "wallpaperengine").installed);
}

TEST_CASE("Lively from its installer is started from its folder") {
    Fixture f;
    f.entry(L"Lively", L"Lively Wallpaper", LR"(C:\Program Files\Lively Wallpaper\)");
    const auto lively = f.app(findWallpaperApps(f.sources), "lively");
    CHECK(lively.installed);
    CHECK(lively.exe == LR"(C:\Program Files\Lively Wallpaper\Lively.exe)");
}

TEST_CASE("Lively with a version in its name is found too") {
    Fixture f;
    f.entry(L"Lively", L"Lively Wallpaper version 2.1", LR"(C:\L)");
    CHECK(f.app(findWallpaperApps(f.sources), "lively").exe == LR"(C:\L\Lively.exe)");
}

TEST_CASE("Lively from the Store is found by its package") {
    Fixture f;
    f.package(L"12030rocksdanister.LivelyWallpaper_2.1.0.0_x64__97hta09mmv6hy");
    const auto lively = f.app(findWallpaperApps(f.sources), "lively");
    CHECK(lively.installed);
    CHECK(lively.package == L"12030rocksdanister.LivelyWallpaper");
}

TEST_CASE("a lookalike name is not taken for Lively") {
    Fixture f;
    f.entry(L"x", L"Lively Wallpaper Pack Extra", nullptr);
    f.package(L"Someone.NotLivelyWallpaper2_1.0.0.0_x64__abc");
    CHECK_FALSE(f.app(findWallpaperApps(f.sources), "lively").installed);
}

TEST_CASE("the UI gets no paths") {
    Fixture f;
    f.entry(L"Lively", L"Lively Wallpaper", LR"(C:\secret\)");
    const auto json = toJson(findWallpaperApps(f.sources));
    CHECK(json.dump().find("secret") == std::string::npos);
    CHECK(json.at(0).size() == 4);
}
