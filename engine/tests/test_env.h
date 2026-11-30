#pragma once
#include <windows.h>

#include <filesystem>
#include <string>

#include "registry.h"

// A throwaway registry key and folder per test. Nothing here can reach real settings.
struct TestEnv {
    std::wstring prefix;
    std::filesystem::path dir;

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

    wincust::RegistryRoot root() const { return wincust::RegistryRoot(prefix); }

    void setRaw(const wincust::SettingDef& def, DWORD type, const void* data, DWORD size) const {
        RegSetKeyValueW(HKEY_CURRENT_USER, (prefix + def.subkey).c_str(), def.name.c_str(), type, data, size);
    }
};
