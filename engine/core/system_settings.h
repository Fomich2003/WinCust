#pragma once
#include <windows.h>

#include <optional>

#include "settings.h"

namespace wincust {

// Settings that are not registry values but documented Windows calls.
class SystemSettings {
public:
    virtual ~SystemSettings() = default;
    // nullopt: this PC does not offer the setting, or its value is one we could not write back.
    virtual std::optional<DWORD> read(SettingKind kind) = 0;
    virtual bool write(SettingKind kind, DWORD value) = 0;
};

}  // namespace wincust
