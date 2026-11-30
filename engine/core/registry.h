#pragma once
#include <windows.h>

#include <optional>
#include <string>
#include <vector>

#include "settings.h"

namespace wincust {

// Raw registry value, or "absent". Absent is not the same as zero.
struct RegValue {
    bool present = false;
    DWORD type = REG_NONE;
    std::vector<BYTE> data;

    bool operator==(const RegValue&) const = default;
};

// Reads and writes allowlisted settings under HKCU. Tests pass a prefix so they never touch real settings.
class RegistryRoot {
public:
    explicit RegistryRoot(std::wstring prefix = L"");

    // nullopt means the value could not be read; an absent value is returned with present == false.
    std::optional<RegValue> read(const SettingDef& def) const;
    bool writeDword(const SettingDef& def, DWORD value) const;
    bool restore(const SettingDef& def, const RegValue& value) const;

private:
    std::wstring path(const SettingDef& def) const;

    std::wstring prefix_;
};

}  // namespace wincust
