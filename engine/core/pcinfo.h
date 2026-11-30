#pragma once
#include <windows.h>

#include <nlohmann/json.hpp>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace wincust {

struct MemoryModule {
    uint64_t megabytes = 0;
    std::optional<int> ratedMts;
    std::optional<int> configuredMts;
    bool operator==(const MemoryModule&) const = default;
};

// Facts about this PC, read without admin rights. A missing value means it could not be read.
struct PcInfo {
    std::optional<std::string> manufacturer;
    std::optional<std::string> model;
    std::optional<std::string> board;
    std::optional<std::string> biosVersion;
    std::optional<std::string> biosDate;
    std::optional<std::string> cpu;
    std::optional<bool> uefi;
    std::optional<bool> secureBoot;
    std::optional<int> refreshRate;
    std::optional<std::vector<MemoryModule>> memory;
    std::vector<std::string> gpus;
};

// Installed memory modules from raw SMBIOS tables (without the Windows header). Empty slots are skipped.
// nullopt when the tables are malformed or hold no module.
std::optional<std::vector<MemoryModule>> parseMemory(std::span<const BYTE> tables);

PcInfo readPcInfo();
nlohmann::json toJson(const PcInfo& info);

}  // namespace wincust
