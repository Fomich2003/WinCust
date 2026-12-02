#pragma once
#include <filesystem>

#include "system_settings.h"

namespace wincust {

class WindowsSettings : public SystemSettings {
public:
    std::optional<DWORD> read(SettingKind kind) override;
    explicit WindowsSettings(std::filesystem::path dataDir) : dataDir_(std::move(dataDir)) {}

    bool write(SettingKind kind, DWORD value) override;
    std::optional<std::wstring> readText(SettingKind kind) override;
    bool writeText(SettingKind kind, const std::wstring& value) override;

private:
    std::filesystem::path dataDir_;
};

}  // namespace wincust
