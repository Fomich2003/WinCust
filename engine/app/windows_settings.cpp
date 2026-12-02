#include "windows_settings.h"

#include <powrprof.h>

#include "desktop_image.h"

namespace wincust {

namespace {

// winnt.h: GUID_POWER_MODE_NONE, _BEST_PERFORMANCE, _BEST_EFFICIENCY. The only values the set call accepts.
constexpr GUID kPowerModes[] = {
    {0, 0, 0, {0, 0, 0, 0, 0, 0, 0, 0}},
    {0xded574b5, 0x45a0, 0x4f42, {0x87, 0x37, 0x46, 0x34, 0x5c, 0x09, 0xc2, 0x38}},
    {0x961cc777, 0x2547, 0x4f9d, {0x81, 0x74, 0x7d, 0x86, 0x18, 0x1b, 0x8a, 0x7a}},
};

struct Switch {
    UINT get;
    UINT set;
};

std::optional<Switch> switchOf(SettingKind kind) {
    switch (kind) {
        case SettingKind::ClientAnimation:
            return Switch{SPI_GETCLIENTAREAANIMATION, SPI_SETCLIENTAREAANIMATION};
        case SettingKind::MenuAnimation:
            return Switch{SPI_GETMENUANIMATION, SPI_SETMENUANIMATION};
        case SettingKind::WindowShadow:
            return Switch{SPI_GETDROPSHADOW, SPI_SETDROPSHADOW};
        case SettingKind::DragFull:
            return Switch{SPI_GETDRAGFULLWINDOWS, SPI_SETDRAGFULLWINDOWS};
        default:
            return std::nullopt;
    }
}

// Without SPIF_SENDCHANGE: that would wait for every window while the engine holds its lock.
// Windows are told afterwards, on another thread.
constexpr UINT kSave = SPIF_UPDATEINIFILE;

}  // namespace

std::optional<DWORD> WindowsSettings::read(SettingKind kind) {
    if (kind == SettingKind::PowerMode) {
        GUID mode{};
        if (PowerGetUserConfiguredACPowerMode(&mode) != ERROR_SUCCESS) return std::nullopt;
        for (DWORD i = 0; i < ARRAYSIZE(kPowerModes); ++i) {
            if (IsEqualGUID(mode, kPowerModes[i])) return i;
        }
        return std::nullopt;
    }
    if (kind == SettingKind::MinimizeAnimation) {
        ANIMATIONINFO info{sizeof(info), 0};
        if (!SystemParametersInfoW(SPI_GETANIMATION, sizeof(info), &info, 0)) return std::nullopt;
        return info.iMinAnimate != 0 ? 1u : 0u;
    }
    const auto spi = switchOf(kind);
    BOOL on = FALSE;
    if (!spi || !SystemParametersInfoW(spi->get, 0, &on, 0)) return std::nullopt;
    return on ? 1u : 0u;
}

std::optional<std::wstring> WindowsSettings::readText(SettingKind kind) {
    if (kind != SettingKind::Wallpaper) return std::nullopt;
    wchar_t current[MAX_PATH] = L"";
    if (!SystemParametersInfoW(SPI_GETDESKWALLPAPER, MAX_PATH, current, 0)) return std::nullopt;
    return stableWallpaperPath(dataDir_, current);
}

bool WindowsSettings::writeText(SettingKind kind, const std::wstring& value) {
    if (kind != SettingKind::Wallpaper) return false;
    return SystemParametersInfoW(SPI_SETDESKWALLPAPER, 0, const_cast<wchar_t*>(value.c_str()), kSave) != FALSE;
}

bool WindowsSettings::write(SettingKind kind, DWORD value) {
    if (kind == SettingKind::PowerMode) {
        return value < ARRAYSIZE(kPowerModes) && PowerSetUserConfiguredACPowerMode(&kPowerModes[value]) == ERROR_SUCCESS;
    }
    if (kind == SettingKind::MinimizeAnimation) {
        ANIMATIONINFO info{sizeof(info), value != 0 ? 1 : 0};
        return SystemParametersInfoW(SPI_SETANIMATION, sizeof(info), &info, kSave) != FALSE;
    }
    const auto spi = switchOf(kind);
    if (!spi) return false;
    if (kind == SettingKind::DragFull) return SystemParametersInfoW(spi->set, value != 0, nullptr, kSave) != FALSE;
    return SystemParametersInfoW(spi->set, 0, reinterpret_cast<void*>(static_cast<ULONG_PTR>(value != 0)), kSave) != FALSE;
}

}  // namespace wincust
