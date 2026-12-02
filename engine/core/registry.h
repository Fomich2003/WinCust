#pragma once
#include <windows.h>

#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "settings.h"
#include "system_settings.h"

namespace wincust {

// Raw registry value, or "absent". Absent is not the same as zero.
struct RegValue {
    bool present = false;
    DWORD type = REG_NONE;
    std::vector<BYTE> data;

    bool operator==(const RegValue&) const = default;
};

// A text value as the registry stores it: UTF-16 with the closing zero.
RegValue textValue(const std::wstring& text);

// Reads and writes allowlisted settings: registry values under HKCU, and Windows calls through `system`.
// Tests pass a prefix and a fake, so they never touch real settings.
class RegistryRoot {
public:
    explicit RegistryRoot(std::wstring prefix = L"", std::shared_ptr<SystemSettings> system = nullptr);

    // nullopt means the value could not be read; an absent value is returned with present == false.
    std::optional<RegValue> read(const SettingDef& def) const;
    bool writeDword(const SettingDef& def, DWORD value) const;
    bool restore(const SettingDef& def, const RegValue& value) const;

private:
    std::wstring path(const SettingDef& def) const;

    std::wstring prefix_;
    std::shared_ptr<SystemSettings> system_;
};

}  // namespace wincust
