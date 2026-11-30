#include "pcinfo.h"

#include "text.h"

namespace wincust {

namespace {

WORD wordAt(std::span<const BYTE> record, size_t at) {
    return at + 1 < record.size() ? static_cast<WORD>(record[at] | (record[at + 1] << 8)) : WORD{0};
}

std::optional<int> speed(WORD value) {
    if (value == 0 || value == 0xFFFF) return std::nullopt;
    return value;
}

std::optional<std::string> machineText(const wchar_t* key, const wchar_t* name) {
    const std::wstring text = readRegText(HKEY_LOCAL_MACHINE, key, name);
    if (text.empty()) return std::nullopt;
    return toUtf8(text);
}

std::optional<std::vector<MemoryModule>> readMemory() {
    const UINT size = GetSystemFirmwareTable('RSMB', 0, nullptr, 0);
    constexpr size_t kHeader = 8;  // RawSMBIOSData before its table bytes
    if (size <= kHeader) return std::nullopt;
    std::vector<BYTE> raw(size);
    if (GetSystemFirmwareTable('RSMB', 0, raw.data(), size) != size) return std::nullopt;
    return parseMemory(std::span<const BYTE>(raw).subspan(kHeader));
}

}  // namespace

std::optional<std::vector<MemoryModule>> parseMemory(std::span<const BYTE> tables) {
    std::vector<MemoryModule> modules;
    size_t at = 0;
    while (at + 4 <= tables.size()) {
        const size_t length = tables[at + 1];
        if (length < 4 || at + length > tables.size()) return std::nullopt;
        const auto record = tables.subspan(at, length);

        // The strings after the record end with two zero bytes.
        size_t end = at + length;
        while (end + 1 < tables.size() && (tables[end] != 0 || tables[end + 1] != 0)) ++end;
        if (end + 1 >= tables.size()) return std::nullopt;

        if (record[0] == 127) break;  // end of table
        const WORD size = wordAt(record, 0x0C);
        if (record[0] == 17 && size != 0) {
            MemoryModule module;
            if (size == 0x7FFF) {
                module.megabytes = wordAt(record, 0x1C) | (static_cast<uint64_t>(wordAt(record, 0x1E) & 0x7FFF) << 16);
            } else if (size != 0xFFFF) {
                module.megabytes = (size & 0x8000) ? (size & 0x7FFF) / 1024 : size;
            }
            module.ratedMts = speed(wordAt(record, 0x15));
            module.configuredMts = speed(wordAt(record, 0x20));
            modules.push_back(module);
        }
        at = end + 2;
    }
    if (modules.empty()) return std::nullopt;
    return modules;
}

PcInfo readPcInfo() {
    constexpr wchar_t kBios[] = LR"(HARDWARE\DESCRIPTION\System\BIOS)";
    PcInfo info;
    info.manufacturer = machineText(kBios, L"SystemManufacturer");
    info.model = machineText(kBios, L"SystemProductName");
    info.board = machineText(kBios, L"BaseBoardProduct");
    info.biosVersion = machineText(kBios, L"BIOSVersion");
    info.biosDate = machineText(kBios, L"BIOSReleaseDate");
    info.cpu = machineText(LR"(HARDWARE\DESCRIPTION\System\CentralProcessor\0)", L"ProcessorNameString");

    FIRMWARE_TYPE firmware = FirmwareTypeUnknown;
    if (GetFirmwareType(&firmware) && firmware != FirmwareTypeUnknown) info.uefi = firmware == FirmwareTypeUefi;

    DWORD enabled = 0;
    DWORD size = sizeof(enabled);
    if (RegGetValueW(HKEY_LOCAL_MACHINE, LR"(SYSTEM\CurrentControlSet\Control\SecureBoot\State)",
                     L"UEFISecureBootEnabled", RRF_RT_REG_DWORD, nullptr, &enabled, &size) == ERROR_SUCCESS) {
        info.secureBoot = enabled == 1;
    }

    DEVMODEW mode{};
    mode.dmSize = sizeof(mode);
    // 0 and 1 mean "hardware default", not a real rate.
    if (EnumDisplaySettingsW(nullptr, ENUM_CURRENT_SETTINGS, &mode) && mode.dmDisplayFrequency > 1) {
        info.refreshRate = static_cast<int>(mode.dmDisplayFrequency);
    }
    DISPLAY_DEVICEW device{};
    device.cb = sizeof(device);
    for (DWORD i = 0; EnumDisplayDevicesW(nullptr, i, &device, 0); ++i) {
        const std::string name = toUtf8(device.DeviceString);
        if (!name.empty() && std::find(info.gpus.begin(), info.gpus.end(), name) == info.gpus.end()) {
            info.gpus.push_back(name);
        }
    }
    info.memory = readMemory();
    return info;
}

nlohmann::json toJson(const PcInfo& info) {
    using nlohmann::json;
    const auto value = [](const auto& field) { return field ? json(*field) : json(nullptr); };
    json memory = nullptr;
    if (info.memory) {
        memory = json::array();
        for (const MemoryModule& m : *info.memory) {
            memory.push_back(
                {{"megabytes", m.megabytes}, {"ratedMts", value(m.ratedMts)}, {"configuredMts", value(m.configuredMts)}});
        }
    }
    return {{"manufacturer", value(info.manufacturer)}, {"model", value(info.model)},
            {"board", value(info.board)},               {"biosVersion", value(info.biosVersion)},
            {"biosDate", value(info.biosDate)},         {"cpu", value(info.cpu)},
            {"uefi", value(info.uefi)},                 {"secureBoot", value(info.secureBoot)},
            {"refreshRate", value(info.refreshRate)},   {"memory", std::move(memory)},
            {"gpus", info.gpus}};
}

}  // namespace wincust
