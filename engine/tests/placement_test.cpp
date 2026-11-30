#include <windows.h>

#include <doctest/doctest.h>

#include "placement.h"

using namespace wincust;

namespace {

bool same(const RECT& a, const RECT& b) {
    return EqualRect(&a, &b) != FALSE;
}

SYSTEMTIME at(WORD second, WORD ms) {
    SYSTEMTIME t{};
    t.wHour = 21;
    t.wMinute = 50;
    t.wSecond = second;
    t.wMilliseconds = ms;
    return t;
}

const RECT kMain{0, 0, 1920, 1040};
const RECT kLeft{-1280, 0, 0, 1024};

}  // namespace

TEST_CASE("a visible widget stays where it is") {
    const RECT r{100, 100, 400, 200};
    CHECK(same(clampToMonitors(r, {kMain, kLeft}), r));
    const RECT onLeft{-900, 50, -600, 150};
    CHECK(same(clampToMonitors(onLeft, {kMain, kLeft}), onLeft));
}

TEST_CASE("a widget on an unplugged monitor moves fully onto the nearest one") {
    CHECK(same(clampToMonitors({-900, 50, -600, 150}, {kMain}), RECT{0, 50, 300, 150}));
    CHECK(same(clampToMonitors({5000, 5000, 5300, 5100}, {kMain, kLeft}), RECT{1620, 940, 1920, 1040}));
}

TEST_CASE("a widget half off the edge is pulled back") {
    CHECK(same(clampToMonitors({1800, 1000, 2100, 1100}, {kMain}), RECT{1620, 940, 1920, 1040}));
}

TEST_CASE("a widget larger than the monitor keeps its top-left corner visible") {
    CHECK(same(clampToMonitors({-50, -50, 2500, 2000}, {kMain}), RECT{0, 0, 2550, 2050}));
}

TEST_CASE("without any monitor the place is unchanged") {
    const RECT r{1, 2, 3, 4};
    CHECK(same(clampToMonitors(r, {}), r));
}

TEST_CASE("widgets pause for full screen, lock and display off") {
    CHECK_FALSE(shouldPause({}));
    CHECK(shouldPause({true, false, false}));
    CHECK(shouldPause({false, true, false}));
    CHECK(shouldPause({false, false, true}));
}

TEST_CASE("no widget needs no timer") {
    CHECK_FALSE(nextDelayMs({}, at(10, 0)).has_value());
    CHECK_FALSE(nextDelayMs({false, true, false, true}, at(10, 0)).has_value());
}

TEST_CASE("the clock wakes up on the minute, or on the second when seconds are shown") {
    CHECK(nextDelayMs({true, false, false, false}, at(10, 250)) == 49750u);
    CHECK(nextDelayMs({true, false, false, false}, at(0, 0)) == 60000u);
    CHECK(nextDelayMs({true, true, false, false}, at(10, 250)) == 750u);
    CHECK(nextDelayMs({true, false, false, false}, at(59, 999)) == 1u);
}

TEST_CASE("the system widget wakes up every two seconds, the earlier one wins") {
    CHECK(nextDelayMs({false, false, true, false}, at(10, 0)) == 2000u);
    CHECK(nextDelayMs({true, false, true, false}, at(59, 500)) == 500u);
    CHECK(nextDelayMs({true, true, true, false}, at(10, 100)) == 900u);
}

TEST_CASE("slow widgets wake up once a minute and never delay faster ones") {
    CHECK(nextDelayMs({false, false, false, false, true}, at(10, 0)) == 60000u);
    CHECK(nextDelayMs({false, false, true, false, true}, at(10, 0)) == 2000u);
    CHECK(nextDelayMs({true, false, false, false, true}, at(50, 0)) == 10000u);
}

TEST_CASE("while paused there is only a slow check") {
    CHECK(nextDelayMs({true, true, true, true}, at(10, 0)) == 5000u);
}

TEST_CASE("cpu load from two readings") {
    CHECK(cpuPercent({0, 0, 0}, {50, 80, 20}) == 50);  // total 100, idle 50
    CHECK(cpuPercent({0, 0, 0}, {100, 100, 0}) == 0);
    CHECK(cpuPercent({10, 10, 10}, {10, 60, 60}) == 100);
    CHECK_FALSE(cpuPercent({5, 5, 5}, {5, 5, 5}).has_value());
    CHECK_FALSE(cpuPercent({50, 50, 50}, {1, 1, 1}).has_value());
}
