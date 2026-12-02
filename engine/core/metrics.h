#pragma once
#include <windows.h>

#include <chrono>
#include <cstdint>
#include <string_view>
#include <vector>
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

std::optional<std::chrono::year_month_day> parseDate(std::string_view text);  // exactly YYYY-MM-DD, a real date
std::wstring countdownText(const std::wstring& title, std::chrono::year_month_day target,
                           std::chrono::year_month_day today, bool ukrainian);
// Month title, weekday header (Monday first), weeks. Every line but the first is 28 characters; today is in [ ].
std::vector<std::wstring> calendarLines(std::chrono::year_month_day today, bool ukrainian);

}  // namespace wincust
