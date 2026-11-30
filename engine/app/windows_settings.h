#pragma once
#include "system_settings.h"

namespace wincust {

class WindowsSettings : public SystemSettings {
public:
    std::optional<DWORD> read(SettingKind kind) override;
    bool write(SettingKind kind, DWORD value) override;
};

}  // namespace wincust
