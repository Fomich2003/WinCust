#pragma once
#include <windows.h>

#include <cstdint>
#include <optional>
#include <string>

namespace wincust {

// Bytes per second between two counter readings; nullopt when no time passed or the counter went back.
std::optional<uint64_t> bytesPerSecond(uint64_t before, uint64_t after, uint64_t elapsedMs);
std::wstring formatRate(uint64_t bytesPerSecond);   // "0 KB/s", "950 KB/s", "1.2 MB/s"
std::wstring formatDisk(wchar_t letter, uint64_t freeBytes, uint64_t totalBytes);  // "C: 17 / 206 GB"
std::wstring batteryText(const SYSTEM_POWER_STATUS& status);  // "BAT 85%", "BAT 85% +", "AC"
// At most `max` characters, with an ellipsis, never half of a surrogate pair, no line breaks.
std::wstring shorten(std::wstring text, size_t max);

}  // namespace wincust
