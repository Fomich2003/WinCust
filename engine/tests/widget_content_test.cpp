#include <windows.h>

#include <doctest/doctest.h>

#include "config.h"
#include "widget_content.h"

using namespace wincust;
using Kind = WidgetText::Kind;
using std::chrono::day;
using std::chrono::month;
using std::chrono::year;
using std::chrono::year_month_day;

namespace {

ClockFacts facts() {
    ClockFacts f;
    f.time = L"21:50";
    f.hours = L"21";
    f.minutes = L"50";
    f.weekday = L"вівторок";
    f.date = L"2 грудня";
    f.hour = 21;
    f.minute = 50;
    f.second = 30;
    return f;
}

bool hasText(const std::vector<WidgetText>& items, const std::wstring& text) {
    for (const auto& i : items) {
        if (i.kind == Kind::Text && i.text.find(text) != std::wstring::npos) return true;
    }
    return false;
}

const year_month_day kToday{year{2026}, month{12}, day{2}};

}  // namespace

TEST_CASE("every clock look shows the time and respects 'show date'") {
    for (int skin = 0; skin < SkinCount::clock; ++skin) {
        CAPTURE(skin);
        ClockFacts f = facts();
        const auto items = clockContent(skin, f);
        const bool time = hasText(items, L"21:50") || (hasText(items, L"21") && hasText(items, L"50")) ||
                          (!items.empty() && items[0].kind == Kind::Dial);
        CHECK(time);
        CHECK(hasText(items, L"2 грудня"));
        f.showDate = false;
        CHECK_FALSE(hasText(clockContent(skin, f), L"2 грудня"));
    }
}

TEST_CASE("the analog clock shows hands, and a second hand only with seconds") {
    ClockFacts f = facts();
    auto items = clockContent(3, f);
    REQUIRE(items[0].kind == Kind::Dial);
    CHECK(items[0].second < 0);
    f.showSeconds = true;
    items = clockContent(3, f);
    CHECK(items[0].second == doctest::Approx(180.0));
}

TEST_CASE("hand angles") {
    const Hands h = handAngles(3, 0, 0);
    CHECK(h.hour == doctest::Approx(90));
    CHECK(h.minute == doctest::Approx(0));
    const Hands h2 = handAngles(21, 30, 15);
    CHECK(h2.hour == doctest::Approx(285));
    CHECK(h2.minute == doctest::Approx(181.5));
    CHECK(h2.second == doctest::Approx(90));
}

TEST_CASE("the wide clock writes the weekday in capitals") {
    CHECK(hasText(clockContent(4, facts()), L"ВІВТОРОК"));
}

TEST_CASE("unknown looks fall back to the first one") {
    CHECK(clockContent(99, facts()) == clockContent(0, facts()));
    CHECK(systemContent(-1, 4, 41, 18) == systemContent(0, 4, 41, 18));
}

TEST_CASE("system looks: lines, bars, one line") {
    CHECK(systemContent(0, 4, 41, 18).size() == 2);
    const auto bars = systemContent(1, 4, 41, 18);
    int count = 0;
    for (const auto& i : bars) {
        if (i.kind == Kind::Bar) {
            ++count;
            CHECK(i.value >= 0);
            CHECK(i.value <= 1);
        }
    }
    CHECK(count == 2);
    const auto line = systemContent(2, 4, 41, 18);
    REQUIRE(line.size() == 1);
    CHECK(line[0].text == L"CPU 4% · RAM 41%");
}

TEST_CASE("disk bars show the used part, also for an empty or odd drive") {
    const auto items = diskContent(1, {{L'C', 25, 100}, {L'D', 0, 0}}, 18);
    std::vector<float> fills;
    for (const auto& i : items) {
        if (i.kind == Kind::Bar) fills.push_back(i.value);
    }
    REQUIRE(fills.size() == 2);
    CHECK(fills[0] == doctest::Approx(0.75));
    CHECK(fills[1] == doctest::Approx(0.0));
}

TEST_CASE("battery bar and missing battery") {
    SYSTEM_POWER_STATUS s{};
    s.ACLineStatus = 0;
    s.BatteryFlag = 1;
    s.BatteryLifePercent = 85;
    const auto items = batteryContent(1, s, 18);
    REQUIRE(items.size() == 2);
    CHECK(items[1].value == doctest::Approx(0.85));
    s.BatteryFlag = 128;
    s.BatteryLifePercent = 255;
    CHECK(batteryContent(1, s, 18).size() == 1);  // no bar without a battery
}

TEST_CASE("music in one line or two") {
    CHECK(musicContent(0, L"Song", L"Band", true, 18).size() == 2);
    CHECK(musicContent(1, L"Song", L"Band", true, 18)[0].text == L"♪ Song — Band");
    CHECK(musicContent(1, L"", L"", false, 18)[0].text == L"♪");
}

TEST_CASE("the big countdown shows the number on its own") {
    const year_month_day target{year{2026}, month{12}, day{24}};
    const auto big = countdownContent(1, L"Канікули", target, kToday, true, 18);
    REQUIRE(big.size() == 2);
    CHECK(big[0].text == L"22");
    CHECK(big[0].size > big[1].size);
    CHECK(big[1].text == L"дн. до: Канікули");
    CHECK(countdownContent(0, L"Канікули", target, kToday, true, 18)[0].text == L"Канікули: ще 22 дн.");
    CHECK(countdownContent(1, L"", std::nullopt, kToday, false, 18)[0].text == L"Set a date");
}

TEST_CASE("calendar looks") {
    CHECK(calendarContent(0, kToday, L"вівторок", L"2 грудня", true, 18)[0].text == L"Грудень 2026");
    const auto compact = calendarContent(1, kToday, L"вівторок", L"2 грудня", true, 18);
    REQUIRE(compact.size() == 2);
    CHECK(compact[0].text == L"2");
    CHECK(compact[1].text == L"вівторок, 2 грудня");
}

TEST_CASE("chosen looks are kept within range") {
    const Config c = Config::fromJson(nlohmann::json::parse(R"({"skins":{"clock":4,"system":7,"calendar":-3,"disk":"1"}})"));
    CHECK(c.skins.clock == 4);
    CHECK(c.skins.system == SkinCount::system - 1);
    CHECK(c.skins.calendar == 0);
    CHECK(c.skins.disk == 0);
    CHECK(Config::fromJson(c.toJson()) == c);
    CHECK(c.widgetsJson().contains("skins"));
}
