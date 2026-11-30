#include <windows.h>

#include <doctest/doctest.h>

#include <algorithm>

#include "installed_apps.h"
#include "test_env.h"

using namespace wincust;

namespace {

struct Fixture {
    TestEnv env;
    AppSources sources{{{HKEY_CURRENT_USER, env.prefix + L"Uninstall"}}, {HKEY_CURRENT_USER, env.prefix + L"Packages"}};

    void entry(const wchar_t* key, const wchar_t* name, const wchar_t* version, const wchar_t* uninstall) {
        const std::wstring path = env.prefix + LR"(Uninstall\)" + key;
        const auto set = [&](const wchar_t* value, const wchar_t* text) {
            if (text) {
                RegSetKeyValueW(HKEY_CURRENT_USER, path.c_str(), value, REG_SZ, text,
                                static_cast<DWORD>((wcslen(text) + 1) * sizeof(wchar_t)));
            }
        };
        set(L"DisplayName", name);
        set(L"DisplayVersion", version);
        set(L"UninstallString", uninstall);
    }
    void package(const std::wstring& name) {
        HKEY key = nullptr;
        RegCreateKeyW(HKEY_CURRENT_USER, (env.prefix + LR"(Packages\)" + name).c_str(), &key);
        RegCloseKey(key);
    }
    std::vector<std::string> ids() {
        std::vector<std::string> out;
        for (const auto& a : findApps(sources)) out.push_back(a.id);
        std::sort(out.begin(), out.end());
        return out;
    }
};

const auto kExists = [](const std::wstring&) { return true; };

}  // namespace

TEST_CASE("known apps are found, unknown ones and entries without an uninstaller are ignored") {
    Fixture f;
    f.entry(L"Windhawk", L"Windhawk v1.7.3", L"1.7.3", LR"("C:\Program Files\Windhawk\uninstall.exe")");
    f.entry(L"Rainmeter", L"Rainmeter", L"4.5.28", LR"(C:\Program Files\Rainmeter\uninst.exe)");
    f.entry(L"Steam App 431960", L"Wallpaper Engine", nullptr, LR"("C:\Steam\steam.exe" steam://uninstall/431960)");
    f.entry(L"Other", L"Some Editor", L"1", LR"(C:\x\u.exe)");
    f.entry(L"StartAllBack", L"StartAllBack", L"3", nullptr);
    CHECK(f.ids() == std::vector<std::string>{"rainmeter", "wallpaperengine", "windhawk"});
}

TEST_CASE("a name that merely contains a known name is not a match") {
    Fixture f;
    f.entry(L"a", L"My Rainmeter Skins", L"1", LR"(C:\x\u.exe)");
    f.entry(L"b", L"Rainmeterish", L"1", LR"(C:\x\u.exe)");
    CHECK(f.ids().empty());
}

TEST_CASE("an app listed twice appears once") {
    Fixture f;
    f.entry(L"a", L"Rainmeter", L"4.5", LR"(C:\x\u.exe)");
    f.entry(L"b", L"Rainmeter", L"4.5", LR"(C:\x\u.exe)");
    CHECK(f.ids() == std::vector<std::string>{"rainmeter"});
}

TEST_CASE("a Store app is found with its version and removed through Windows") {
    Fixture f;
    f.package(L"28017CharlesMilette.TranslucentTB_2026.2.0.0_x64__v826wp6bftszj");
    f.package(L"Someone.Else_1.0.0.0_x64__abc");
    const auto apps = findApps(f.sources);
    REQUIRE(apps.size() == 1);
    CHECK(apps[0].id == "translucenttb");
    CHECK(apps[0].version == "2026.2.0.0");
    CHECK(apps[0].store);
}

TEST_CASE("missing keys give an empty list") {
    Fixture f;
    CHECK(findApps(f.sources).empty());
}

TEST_CASE("the uninstall command never reaches the UI and nothing claims to be replaced yet") {
    Fixture f;
    f.entry(L"Rainmeter", L"Rainmeter", L"4.5.28", LR"(C:\secret\uninst.exe)");
    const auto json = toJson(findApps(f.sources));
    CHECK(json.dump().find("uninst") == std::string::npos);
    CHECK(json.at(0).at("replaced") == false);
    CHECK(json.at(0).size() == 4);
}

TEST_CASE("the real sources are machine-wide only") {
    for (const auto& [root, path] : AppSources::windows().uninstallKeys) CHECK(root == HKEY_LOCAL_MACHINE);
}

TEST_CASE("uninstall strings are split safely") {
    const auto quoted = parseUninstall(LR"("C:\Program Files\A\u.exe" /x "y z")", kExists);
    REQUIRE(quoted.has_value());
    CHECK(quoted->exe == LR"(C:\Program Files\A\u.exe)");
    CHECK(quoted->args == LR"(/x "y z")");

    const auto bare = parseUninstall(LR"(C:\Program Files\A\u.exe /S)", kExists);
    REQUIRE(bare.has_value());
    CHECK(bare->exe == LR"(C:\Program Files\A\u.exe)");
    CHECK(bare->args == L"/S");
}

TEST_CASE("unsafe uninstall strings are refused") {
    for (const wchar_t* text : {L"", L"u.exe", LR"(\\server\share\u.exe)", LR"("C:\a\u.exe)", LR"(C:\a\script.bat)",
                                LR"(C:\a\..\b\u.exe)", LR"(cmd /c del x)", LR"(C:relative.exe)"}) {
        CHECK_FALSE(parseUninstall(text, kExists).has_value());
    }
    CHECK_FALSE(parseUninstall(LR"(C:\a\u.exe)", [](const std::wstring&) { return false; }).has_value());
}
