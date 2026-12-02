#include <windows.h>

#include <doctest/doctest.h>

#include "config.h"
#include "metrics.h"

using namespace wincust;
using nlohmann::json;
using std::chrono::day;
using std::chrono::month;
using std::chrono::year;
using std::chrono::year_month_day;

namespace {
year_month_day ymd(int y, unsigned m, unsigned d) { return year_month_day{year{y}, month{m}, day{d}}; }
}  // namespace

TEST_CASE("dates are read strictly") {
    CHECK(parseDate("2026-12-24") == ymd(2026, 12, 24));
    CHECK_FALSE(parseDate("2026-02-30").has_value());
    CHECK_FALSE(parseDate("2026-1-5").has_value());
    CHECK_FALSE(parseDate("24.12.2026").has_value());
    CHECK_FALSE(parseDate("").has_value());
}

TEST_CASE("countdown text in both languages") {
    const auto today = ymd(2026, 12, 2);
    CHECK(countdownText(L"Канікули", ymd(2026, 12, 24), today, true) == L"Канікули: ще 22 дн.");
    CHECK(countdownText(L"Holidays", ymd(2026, 12, 24), today, false) == L"Holidays: 22 days left");
    CHECK(countdownText(L"Канікули", today, today, true) == L"Канікули: сьогодні");
    CHECK(countdownText(L"", ymd(2026, 12, 1), today, false) == L"1 day ago");
    CHECK(countdownText(L"", ymd(2026, 12, 3), today, false) == L"1 day left");
    CHECK(countdownText(L"Рік", ymd(2027, 1, 1), ymd(2026, 12, 31), true) == L"Рік: ще 1 дн.");
}

TEST_CASE("calendar starts on Monday, marks today and lines up") {
    const auto lines = calendarLines(ymd(2026, 12, 2), true);
    REQUIRE(lines.size() >= 6);
    CHECK(lines[0] == L"Грудень 2026");
    CHECK(lines[1] == L" Пн  Вт  Ср  Чт  Пт  Сб  Нд ");
    CHECK(lines[2] == L"      1 [ 2]  3   4   5   6 ");  // 1 December 2026 is a Tuesday
    CHECK(lines[2].substr(0, 4) == L"    ");
    for (size_t i = 1; i < lines.size(); ++i) CHECK(lines[i].size() == 28);
    CHECK(calendarLines(ymd(2026, 2, 10), false)[0] == L"February 2026");
}

TEST_CASE("calendar of a month that starts on Monday has no empty first cells") {
    const auto lines = calendarLines(ymd(2026, 6, 15), false);  // 1 June 2026 is a Monday
    CHECK(lines[1] == L" Mo  Tu  We  Th  Fr  Sa  Su ");
    CHECK(lines[2].starts_with(L"  1 "));
}

TEST_CASE("widget style is read safely") {
    const Config c = Config::fromJson(json::parse(
        R"({"style":{"color":"#ff8800","background":2,"opacity":250,"font":9,"scale":10},"notes":{"enabled":true,"x":5,"y":6}})"));
    CHECK(c.style.color == "#FF8800");
    CHECK(c.style.background == 2);
    CHECK(c.style.opacity == 100);
    CHECK(c.style.font == 3);
    CHECK(c.style.scale == 70);
    CHECK(c.notes == WidgetPlace{true, 5, 6});
    CHECK(Config::fromJson(json::parse(R"({"style":{"color":"red"}})")).style.color == "#FFFFFF");
    CHECK(Config::fromJson(json::parse(R"({"style":{"color":"#12345"}})")).style.color == "#FFFFFF");
}

TEST_CASE("texts are cut to size and lose control characters") {
    const Config c = Config::fromJson(json{{"notesText", std::string("a\tb\r\nc") + std::string(400, 'x')},
                                           {"countdownTitle", "line\nbreak"},
                                           {"countdownDate", "2026-12-24"}});
    CHECK(c.notesText.starts_with("ab\nc"));
    CHECK(c.notesText.size() == 300);
    CHECK(c.countdownTitle == "linebreak");
    CHECK(c.countdownDate == "2026-12-24");
    CHECK(Config::fromJson(json{{"countdownDate", "2026-13-01"}}).countdownDate.empty());
    // A multi-byte letter is never cut in half.
    std::string ukrainian;
    for (int i = 0; i < 400; ++i) ukrainian += "\xD1\x97";  // ї
    const Config u = Config::fromJson(json{{"notesText", ukrainian}});
    CHECK(u.notesText.size() == 600);
    CHECK(json(u.notesText).dump().size() > 0);
}

TEST_CASE("saved looks keep only allowed settings and sane widgets") {
    json looks = json::array();
    looks.push_back({{"name", "  Night  "},
                     {"settings", {{"theme.apps", 0}, {"taskbar.search", 9}, {"HKLM\\x", 1}, {"anim.client", "0"}}},
                     {"widgets", {{"clock", {{"enabled", true}, {"size", 999}}}, {"myLooks", json::array()}}}});
    looks.push_back({{"name", ""}, {"settings", json::object()}});
    looks.push_back({{"settings", json::object()}});
    for (int i = 0; i < 30; ++i) looks.push_back({{"name", "L" + std::to_string(i)}, {"settings", json::object()}});
    const Config c = Config::fromJson(json{{"myLooks", looks}});
    REQUIRE(c.myLooks.size() == 20);
    CHECK(c.myLooks[0].name == "Night");
    CHECK(c.myLooks[0].settings == std::map<std::string, uint32_t>{{"theme.apps", 0}});
    CHECK(c.myLooks[0].widgets.at("clock").at("enabled") == true);
    CHECK(c.myLooks[0].widgets.at("clock").at("size") == 96);
    CHECK_FALSE(c.myLooks[0].widgets.contains("myLooks"));
    CHECK(c.myLooks[1].name == "L0");
}

TEST_CASE("everything survives a save and load") {
    Config c;
    c.style = {"#00FF7F", 1, 40, 2, 130};
    c.notes = {true, 1, 2};
    c.countdown = {true, 3, 4};
    c.calendar = {true, 5, 6};
    c.notesText = "Купити хліб\nДЗ з алгебри";
    c.countdownTitle = "Канікули";
    c.countdownDate = "2026-12-24";
    c.myLooks.push_back({"Мій", {{"theme.apps", 0}}, c.widgetsJson()});
    CHECK(Config::fromJson(c.toJson()) == c);
}
