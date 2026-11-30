#include <windows.h>

#include <doctest/doctest.h>

#include "metrics.h"

using namespace wincust;

namespace {
constexpr uint64_t kGb = 1024ull * 1024 * 1024;

SYSTEM_POWER_STATUS power(BYTE line, BYTE flag, BYTE percent) {
    SYSTEM_POWER_STATUS s{};
    s.ACLineStatus = line;
    s.BatteryFlag = flag;
    s.BatteryLifePercent = percent;
    return s;
}
}  // namespace

TEST_CASE("rate between two readings") {
    CHECK(bytesPerSecond(1000, 3000, 2000) == 1000u);
    CHECK(bytesPerSecond(5, 5, 2000) == 0u);
    CHECK_FALSE(bytesPerSecond(0, 10, 0).has_value());
    CHECK_FALSE(bytesPerSecond(10, 0, 1000).has_value());  // adapter was reset
}

TEST_CASE("rates are readable") {
    CHECK(formatRate(0) == L"0 KB/s");
    CHECK(formatRate(1023) == L"0 KB/s");
    CHECK(formatRate(950 * 1024) == L"950 KB/s");
    CHECK(formatRate(1024 * 1024) == L"1.0 MB/s");
    CHECK(formatRate(1024 * 1024 * 12 + 1024 * 1024 / 2) == L"12.5 MB/s");
}

TEST_CASE("disk text shows free and total space") {
    CHECK(formatDisk(L'C', 17 * kGb, 206 * kGb) == L"C: 17 / 206 GB");
    CHECK(formatDisk(L'D', 0, 0) == L"D: 0 / 0 GB");
}

TEST_CASE("battery text") {
    CHECK(batteryText(power(0, 1, 85)) == L"BAT 85%");
    CHECK(batteryText(power(1, 8, 85)) == L"BAT 85% +");
    CHECK(batteryText(power(1, 1, 100)) == L"BAT 100%");
    CHECK(batteryText(power(1, 128, 255)) == L"AC");   // no battery
    CHECK(batteryText(power(1, 255, 255)) == L"BAT ?");  // unknown
}

TEST_CASE("long titles are shortened safely") {
    CHECK(shorten(L"short", 10) == L"short");
    CHECK(shorten(L"abcdefghij", 5) == L"abcd…");
    CHECK(shorten(L"a\r\nb\tc", 10) == L"a  b c");
    CHECK(shorten(L"abc\xD83D\xDE00xyz", 5) == L"abc…");  // would split the emoji
    CHECK(shorten(L"", 5).empty());
}
