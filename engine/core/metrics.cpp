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

std::optional<std::chrono::year_month_day> parseDate(std::string_view text) {
    if (text.size() != 10 || text[4] != '-' || text[7] != '-') return std::nullopt;
    for (const size_t i : {0, 1, 2, 3, 5, 6, 8, 9}) {
        if (text[i] < '0' || text[i] > '9') return std::nullopt;
    }
    const auto number = [&](size_t from, size_t count) {
        int value = 0;
        for (size_t i = from; i < from + count; ++i) value = value * 10 + (text[i] - '0');
        return value;
    };
    const std::chrono::year_month_day date{std::chrono::year{number(0, 4)},
                                           std::chrono::month{static_cast<unsigned>(number(5, 2))},
                                           std::chrono::day{static_cast<unsigned>(number(8, 2))}};
    if (!date.ok()) return std::nullopt;
    return date;
}

std::wstring countdownText(const std::wstring& title, std::chrono::year_month_day target,
                           std::chrono::year_month_day today, bool ukrainian) {
    const int days = static_cast<int>((std::chrono::sys_days{target} - std::chrono::sys_days{today}).count());
    std::wstring text;
    if (days == 0) {
        text = ukrainian ? L"сьогодні" : L"today";
    } else if (days > 0) {
        text = ukrainian ? L"ще " + std::to_wstring(days) + L" дн."
                         : std::to_wstring(days) + (days == 1 ? L" day left" : L" days left");
    } else {
        text = ukrainian ? L"минуло " + std::to_wstring(-days) + L" дн."
                         : std::to_wstring(-days) + (days == -1 ? L" day ago" : L" days ago");
    }
    return title.empty() ? text : title + L": " + text;
}

std::vector<std::wstring> calendarLines(std::chrono::year_month_day today, bool ukrainian) {
    using namespace std::chrono;
    static const wchar_t* const kUk[] = {L"Січень", L"Лютий",    L"Березень", L"Квітень", L"Травень",  L"Червень",
                                         L"Липень", L"Серпень",  L"Вересень", L"Жовтень", L"Листопад", L"Грудень"};
    static const wchar_t* const kEn[] = {L"January", L"February", L"March",     L"April",   L"May",      L"June",
                                         L"July",    L"August",   L"September", L"October", L"November", L"December"};
    const unsigned m = static_cast<unsigned>(today.month());
    std::vector<std::wstring> lines = {std::wstring(ukrainian ? kUk[m - 1] : kEn[m - 1]) + L" " +
                                       std::to_wstring(static_cast<int>(today.year()))};
    lines.push_back(ukrainian ? L" Пн  Вт  Ср  Чт  Пт  Сб  Нд " : L" Mo  Tu  We  Th  Fr  Sa  Su ");

    const year_month_day first{today.year(), today.month(), day{1}};
    const unsigned offset = (weekday{sys_days{first}}.iso_encoding() + 6) % 7;  // Monday = 0
    const unsigned lastDay = static_cast<unsigned>(year_month_day_last{today.year(), month_day_last{today.month()}}.day());
    std::wstring row(offset * 4, L' ');
    for (unsigned d = 1; d <= lastDay; ++d) {
        std::wstring number = (d < 10 ? L" " : L"") + std::to_wstring(d);
        row += d == static_cast<unsigned>(today.day()) ? L"[" + number + L"]" : L" " + number + L" ";
        if (row.size() == 28) {
            lines.push_back(row);
            row.clear();
        }
    }
    if (!row.empty()) lines.push_back(row + std::wstring(28 - row.size(), L' '));
    return lines;
}

}  // namespace wincust
