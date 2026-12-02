#pragma once
#include <windows.h>

#include <filesystem>
#include <map>
#include <memory>
#include <set>
#include <string>

#include "registry.h"

// Stands in for the Windows calls, so no test changes the real power mode or animations.
struct FakeSystem : wincust::SystemSettings {
    std::map<wincust::SettingKind, DWORD> values = {
        {wincust::SettingKind::PowerMode, 0},     {wincust::SettingKind::ClientAnimation, 1},
        {wincust::SettingKind::MinimizeAnimation, 1}, {wincust::SettingKind::MenuAnimation, 1},
        {wincust::SettingKind::WindowShadow, 1},  {wincust::SettingKind::DragFull, 1}};
    std::set<wincust::SettingKind> broken;
    std::map<wincust::SettingKind, std::wstring> texts = {{wincust::SettingKind::Wallpaper, L""}};

    std::optional<DWORD> read(wincust::SettingKind kind) override {
        const auto it = values.find(kind);
        if (it == values.end() || broken.contains(kind)) return std::nullopt;
        return it->second;
    }
    bool write(wincust::SettingKind kind, DWORD value) override {
        if (broken.contains(kind)) return false;
        values[kind] = value;
        return true;
    }
    std::optional<std::wstring> readText(wincust::SettingKind kind) override {
        const auto it = texts.find(kind);
        if (it == texts.end() || broken.contains(kind)) return std::nullopt;
        return it->second;
    }
    bool writeText(wincust::SettingKind kind, const std::wstring& value) override {
        if (broken.contains(kind)) return false;
        texts[kind] = value;
        return true;
    }
};

// A throwaway registry key and folder per test. Nothing here can reach real settings.
struct TestEnv {
    std::wstring prefix;
    std::filesystem::path dir;
    std::shared_ptr<FakeSystem> system = std::make_shared<FakeSystem>();

    TestEnv() {
        static int counter = 0;
        const std::wstring tag = std::to_wstring(GetCurrentProcessId()) + L"-" + std::to_wstring(++counter);
        prefix = LR"(Software\WinCust\Test\)" + tag + LR"(\)";
        dir = std::filesystem::temp_directory_path() / (L"wincust-test-" + tag);
        std::filesystem::create_directories(dir);
    }
    ~TestEnv() {
        RegDeleteTreeW(HKEY_CURRENT_USER, prefix.substr(0, prefix.size() - 1).c_str());
        std::error_code ec;
        std::filesystem::remove_all(dir, ec);
    }
    TestEnv(const TestEnv&) = delete;
    TestEnv& operator=(const TestEnv&) = delete;

    wincust::RegistryRoot root() const { return wincust::RegistryRoot(prefix, system); }

    void setRaw(const wincust::SettingDef& def, DWORD type, const void* data, DWORD size) const {
        RegSetKeyValueW(HKEY_CURRENT_USER, (prefix + def.subkey).c_str(), def.name.c_str(), type, data, size);
    }
};
