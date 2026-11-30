#include "metrics.h"

#include <cwchar>

namespace wincust {

std::optional<uint64_t> bytesPerSecond(uint64_t before, uint64_t after, uint64_t elapsedMs) {
    if (elapsedMs == 0 || after < before) return std::nullopt;
    return (after - before) * 1000 / elapsedMs;
}

std::wstring formatRate(uint64_t rate) {
    constexpr uint64_t kKb = 1024;
    constexpr uint64_t kMb = 1024 * 1024;
    if (rate < kMb) return std::to_wstring(rate / kKb) + L" KB/s";
    wchar_t text[48];
    swprintf_s(text, L"%.1f MB/s", static_cast<double>(rate) / static_cast<double>(kMb));
    return text;
}

std::wstring formatDisk(wchar_t letter, uint64_t freeBytes, uint64_t totalBytes) {
    constexpr uint64_t kGb = 1024ull * 1024 * 1024;
    return std::wstring(1, letter) + L": " + std::to_wstring(freeBytes / kGb) + L" / " +
           std::to_wstring(totalBytes / kGb) + L" GB";
}

std::wstring batteryText(const SYSTEM_POWER_STATUS& status) {
    constexpr BYTE kUnknown = 255;
    constexpr BYTE kNoBattery = 128;
    constexpr BYTE kCharging = 8;
    if (status.BatteryFlag != kUnknown && (status.BatteryFlag & kNoBattery)) return L"AC";
    if (status.BatteryLifePercent == kUnknown) return L"BAT ?";
    std::wstring text = L"BAT " + std::to_wstring(status.BatteryLifePercent) + L"%";
    if (status.BatteryFlag != kUnknown && (status.BatteryFlag & kCharging)) text += L" +";
    return text;
}

std::wstring shorten(std::wstring text, size_t max) {
    for (wchar_t& c : text) {
        if (c < L' ') c = L' ';
    }
    if (text.size() <= max) return text;
    size_t keep = max - 1;
    if (keep > 0 && IS_HIGH_SURROGATE(text[keep - 1])) --keep;
    text.resize(keep);
    return text + L'…';
}

}  // namespace wincust
