#pragma once
#include <windows.h>

#include <optional>
#include <string>

#include "settings.h"

namespace wincust {

// Settings that are not registry values but documented Windows calls.
class SystemSettings {
public:
    virtual ~SystemSettings() = default;
    // nullopt: this PC does not offer the setting, or its value is one we could not write back.
    virtual std::optional<DWORD> read(SettingKind kind) = 0;
    virtual bool write(SettingKind kind, DWORD value) = 0;
    // Settings whose value is text, like the wallpaper.
    virtual std::optional<std::wstring> readText(SettingKind) { return std::nullopt; }
    virtual bool writeText(SettingKind, const std::wstring&) { return false; }
};

}  // namespace wincust
