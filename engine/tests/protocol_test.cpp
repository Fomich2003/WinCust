#include <windows.h>

#include <doctest/doctest.h>

#include <nlohmann/json.hpp>

#include "atomic_file.h"
#include "engine_service.h"
#include "test_env.h"

using namespace wincust;
using nlohmann::json;

namespace {

struct Fixture {
    TestEnv env;
    uint64_t now = 1000;
    bool autostart = false;
    int configChanges = 0;
    int restoreStarts = 0;
    uint64_t restoreWindow = 0;
    bool restoreStartWorks = true;
    std::string restoreState = "idle";
    EngineService service{env.root(), env.dir, hooks()};

    Fixture() {
        env.root().writeDword(*findSetting("theme.apps"), 1);
        service.start();
    }
    EngineService::Hooks hooks() {
        EngineService::Hooks h;
        h.nowMs = [this] { return now; };
        h.autostartGet = [this] { return autostart; };
        h.autostartSet = [this](bool on) {
            autostart = on;
            return true;
        };
        h.configChanged = [this](const Config&) { ++configChanges; };
        h.startRestorePoint = [this](uint64_t window) {
            restoreWindow = window;
            ++restoreStarts;
            if (restoreStartWorks) restoreState = "waiting";
            return restoreStartWorks;
        };
        h.restorePointState = [this] { return restoreState; };
        return h;
    }
    json send(std::string_view line) { return json::parse(service.handleMessage(line)); }
    Snapshot current() const {
        Snapshot s;
        for (const SettingDef& d : settingDefs()) s[d.id] = env.root().read(d).value();
        return s;
    }
};

}  // namespace

TEST_CASE("bad messages are refused and change nothing") {
    Fixture f;
    const Snapshot before = f.current();
    const std::string huge = R"({"id":1,"cmd":"getState","x":")" + std::string(70 * 1024, 'a') + R"("})";
    const std::string deep = std::string(20000, '[');
    for (const std::string& line : std::vector<std::string>{
             "", "nonsense", "[]", "1", R"({"cmd":"getState"})", R"({"id":"a","cmd":"getState"})",
             R"({"id":1})", R"({"id":1,"cmd":7})", R"({"id":1,"cmd":"format"})", huge, deep,
             R"({"id":1,"cmd":"apply"})", R"({"id":1,"cmd":"apply","values":[]})",
             R"({"id":1,"cmd":"apply","values":{}})",
             R"({"id":1,"cmd":"apply","values":{"HKLM\\Software\\X":1}})",
             R"({"id":1,"cmd":"apply","values":{"theme.apps":"0"}})",
             R"({"id":1,"cmd":"apply","values":{"theme.apps":-1}})",
             R"({"id":1,"cmd":"apply","values":{"theme.apps":0.5}})",
             R"({"id":1,"cmd":"apply","values":{"theme.apps":4294967296}})",
             R"({"id":1,"cmd":"restoreAll","overwriteOutside":"yes"})",
             R"({"id":1,"cmd":"setConfig","config":7})"}) {
        CAPTURE(line.substr(0, 80));
        const json reply = f.send(line);
        CHECK(reply.at("ok") == false);
        CHECK(reply.contains("error"));
    }
    CHECK(f.current() == before);
    CHECK(f.configChanges == 0);
}

TEST_CASE("a reply carries the id of its request") {
    Fixture f;
    CHECK(f.send(R"({"id":42,"cmd":"getState"})").at("id") == 42);
}

TEST_CASE("getState reports values, absent ones as null, and ranges") {
    Fixture f;
    const json r = f.send(R"({"id":1,"cmd":"getState"})");
    REQUIRE(r.at("ok") == true);
    CHECK(r.at("settings").at("theme.apps").at("value") == 1);
    CHECK(r.at("settings").at("taskbar.alignment").at("value").is_null());
    CHECK(r.at("settings").at("taskbar.search").at("max") == 3);
    CHECK(r.at("pending") == false);
    CHECK(r.at("rollbackProblem") == false);
}

TEST_CASE("a valid apply waits 15 seconds and then rolls back by itself") {
    Fixture f;
    const Snapshot before = f.current();
    const json r = f.send(R"({"id":1,"cmd":"apply","values":{"theme.apps":0,"taskbar.alignment":0}})");
    REQUIRE(r.at("ok") == true);
    CHECK(r.at("secondsLeft") == 15);
    CHECK(f.service.needsTick());
    CHECK(f.current() != before);

    f.now += 14999;
    f.service.tick();
    CHECK(f.send(R"({"id":2,"cmd":"getState"})").at("secondsLeft") == 1);
    CHECK(f.current() != before);

    f.now += 1;
    f.service.tick();
    CHECK(f.current() == before);
    CHECK_FALSE(f.service.needsTick());
}

TEST_CASE("widgets applied together with settings go back together, at their new places") {
    Fixture f;
    f.send(R"({"id":1,"cmd":"setConfig","config":{"language":"uk"}})");
    REQUIRE(f.send(R"({"id":2,"cmd":"apply","values":{"theme.apps":0},"config":{"language":"uk","clock":{"enabled":true,"x":5,"y":6}}})")
                .at("ok") == true);
    CHECK(f.service.config().clock.enabled);
    Config moved = f.service.config();
    moved.move(WidgetId::Clock, 700, 300);
    f.service.setConfig(moved);

    f.now += 15000;
    f.service.tick();
    CHECK_FALSE(f.service.config().clock.enabled);
    CHECK(f.service.config().clock.x == 700);
    CHECK(f.service.config().language == "uk");
    CHECK_FALSE(std::filesystem::exists(f.env.dir / "widgets-before.json"));
}

TEST_CASE("kept widgets stay, also after a restart") {
    Fixture f;
    f.send(R"({"id":1,"cmd":"apply","values":{"theme.apps":0},"config":{"clock":{"enabled":true}}})");
    REQUIRE(f.send(R"({"id":2,"cmd":"keep"})").at("ok") == true);
    EngineService next(f.env.root(), f.env.dir, f.hooks());
    next.start();
    CHECK(next.config().clock.enabled);
}

TEST_CASE("after a crash the widgets of an unconfirmed apply go back too") {
    Fixture f;
    f.send(R"({"id":1,"cmd":"apply","values":{"theme.apps":0},"config":{"clock":{"enabled":true}}})");
    EngineService next(f.env.root(), f.env.dir, f.hooks());
    next.start();
    CHECK_FALSE(next.config().clock.enabled);
}

TEST_CASE("return everything during the countdown also takes the new widgets back") {
    Fixture f;
    f.send(R"({"id":1,"cmd":"apply","values":{"theme.apps":0},"config":{"clock":{"enabled":true}}})");
    REQUIRE(f.send(R"({"id":2,"cmd":"restoreAll"})").at("ok") == true);
    CHECK_FALSE(f.service.config().clock.enabled);
    CHECK_FALSE(std::filesystem::exists(f.env.dir / "widgets-before.json"));
}

TEST_CASE("a refused apply leaves the widgets alone") {
    Fixture f;
    CHECK(f.send(R"({"id":1,"cmd":"apply","values":{"nope":0},"config":{"clock":{"enabled":true}}})").at("ok") == false);
    CHECK(f.send(R"({"id":1,"cmd":"apply","values":{"theme.apps":0},"config":7})").at("ok") == false);
    CHECK_FALSE(f.service.config().clock.enabled);
    CHECK_FALSE(std::filesystem::exists(f.env.dir / "widgets-before.json"));
}

TEST_CASE("keep stops the countdown for good") {
    Fixture f;
    f.send(R"({"id":1,"cmd":"apply","values":{"theme.apps":0}})");
    const Snapshot applied = f.current();
    CHECK(f.send(R"({"id":2,"cmd":"keep"})").at("ok") == true);
    CHECK_FALSE(f.service.needsTick());
    f.now += 60000;
    f.service.tick();
    CHECK(f.current() == applied);
    CHECK(f.send(R"({"id":3,"cmd":"keep"})").at("ok") == false);
}

TEST_CASE("keep arriving after the time is up does not keep") {
    Fixture f;
    const Snapshot before = f.current();
    f.send(R"({"id":1,"cmd":"apply","values":{"theme.apps":0}})");
    f.now += 15000;
    CHECK(f.send(R"({"id":2,"cmd":"keep"})").at("ok") == false);
    CHECK(f.current() == before);
}

TEST_CASE("undo rolls back at once") {
    Fixture f;
    const Snapshot before = f.current();
    f.send(R"({"id":1,"cmd":"apply","values":{"theme.apps":0}})");
    CHECK(f.send(R"({"id":2,"cmd":"undo"})").at("ok") == true);
    CHECK(f.current() == before);
    CHECK_FALSE(f.service.needsTick());
}

TEST_CASE("shutdown rolls back an unconfirmed apply") {
    Fixture f;
    const Snapshot before = f.current();
    f.send(R"({"id":1,"cmd":"apply","values":{"theme.apps":0}})");
    f.service.shutdown();
    CHECK(f.current() == before);
}

TEST_CASE("start rolls back what the previous run left") {
    Fixture f;
    const Snapshot before = f.current();
    f.send(R"({"id":1,"cmd":"apply","values":{"theme.apps":0}})");
    EngineService next(f.env.root(), f.env.dir, f.hooks());
    next.start();
    CHECK(f.current() == before);
}

TEST_CASE("a journal that cannot be read is reported") {
    Fixture f;
    REQUIRE(writeFileAtomic(f.env.dir / "pending.json", "garbage"));
    EngineService next(f.env.root(), f.env.dir, f.hooks());
    next.start();
    CHECK(json::parse(next.handleMessage(R"({"id":1,"cmd":"getState"})")).at("rollbackProblem") == true);
}

TEST_CASE("restoreAll reports values changed outside and needs permission") {
    Fixture f;
    const Snapshot before = f.current();
    f.send(R"({"id":1,"cmd":"apply","values":{"theme.apps":0,"taskbar.search":1}})");
    f.send(R"({"id":2,"cmd":"keep"})");
    f.env.root().writeDword(*findSetting("taskbar.search"), 3);
    const json r = f.send(R"({"id":3,"cmd":"restoreAll"})");
    CHECK(r.at("ok") == false);
    CHECK(r.at("changedOutside") == json::array({"taskbar.search"}));
    CHECK(f.send(R"({"id":4,"cmd":"restoreAll","overwriteOutside":true})").at("ok") == true);
    CHECK(f.current() == before);
}

TEST_CASE("config and autostart are saved and reported") {
    Fixture f;
    CHECK(f.send(R"({"id":1,"cmd":"getConfig"})").at("autostart") == false);
    const json r = f.send(
        R"({"id":2,"cmd":"setConfig","config":{"language":"uk","clock":{"enabled":true,"size":40}},"autostart":true})");
    REQUIRE(r.at("ok") == true);
    CHECK(f.configChanges == 1);
    CHECK(f.autostart);
    const json c = f.send(R"({"id":3,"cmd":"getConfig"})");
    CHECK(c.at("config").at("language") == "uk");
    CHECK(c.at("config").at("clock").at("size") == 40);
    CHECK(c.at("autostart") == true);
    CHECK(Config::load(f.env.dir / "config.json").clock.enabled);
}

TEST_CASE("setConfig without autostart leaves autostart alone") {
    Fixture f;
    f.autostart = true;
    f.send(R"({"id":1,"cmd":"setConfig","config":{"language":"en"}})");
    CHECK(f.autostart);
}

TEST_CASE("editWidgets passes the switch on and refuses anything else") {
    TestEnv env;
    std::vector<bool> seen;
    EngineService::Hooks h;
    h.nowMs = [] { return uint64_t{1}; };
    h.editWidgets = [&](bool on) { seen.push_back(on); };
    EngineService service(env.root(), env.dir, h);
    service.start();
    const auto ok = [&](const char* line) { return json::parse(service.handleMessage(line)).at("ok") == true; };
    CHECK(ok(R"({"id":1,"cmd":"editWidgets","on":true})"));
    CHECK(ok(R"({"id":1,"cmd":"editWidgets","on":false})"));
    CHECK_FALSE(ok(R"({"id":1,"cmd":"editWidgets"})"));
    CHECK_FALSE(ok(R"({"id":1,"cmd":"editWidgets","on":1})"));
    CHECK(seen == std::vector<bool>{true, false});
}

TEST_CASE("opening wallpaper apps and links passes only strings to the hooks") {
    TestEnv env;
    std::vector<std::string> apps;
    std::vector<std::string> links;
    EngineService::Hooks h;
    h.nowMs = [] { return uint64_t{1}; };
    h.openWallpaperApp = [&](const std::string& id) {
        apps.push_back(id);
        return id == "lively";
    };
    h.openLink = [&](const std::string& id) {
        links.push_back(id);
        return id == "lively-get";
    };
    EngineService service(env.root(), env.dir, h);
    service.start();
    const auto ok = [&](const char* line) { return json::parse(service.handleMessage(line)).at("ok") == true; };
    CHECK(ok(R"({"id":1,"cmd":"openWallpaperApp","app":"lively"})"));
    CHECK_FALSE(ok(R"({"id":1,"cmd":"openWallpaperApp","app":"notepad"})"));
    CHECK_FALSE(ok(R"({"id":1,"cmd":"openWallpaperApp","app":1})"));
    CHECK(ok(R"({"id":1,"cmd":"openLink","link":"lively-get"})"));
    CHECK_FALSE(ok(R"({"id":1,"cmd":"openLink","link":"https://example.com"})"));
    CHECK_FALSE(ok(R"({"id":1,"cmd":"openLink"})"));
    CHECK(apps == std::vector<std::string>{"lively", "notepad"});
    CHECK(links == std::vector<std::string>{"lively-get", "https://example.com"});
}

TEST_CASE("removing an app and restarting need an explicit confirmation") {
    TestEnv env;
    std::vector<std::string> removed;
    int restarts = 0;
    EngineService::Hooks h;
    h.nowMs = [] { return uint64_t{1}; };
    h.uninstallApp = [&](const std::string& id) {
        removed.push_back(id);
        return id == "rainmeter";
    };
    h.restartToFirmware = [&] { return ++restarts > 0; };
    EngineService service(env.root(), env.dir, h);
    service.start();
    const auto ok = [&](const char* line) { return json::parse(service.handleMessage(line)).at("ok") == true; };

    for (const char* line : {R"({"id":1,"cmd":"uninstallApp","app":"rainmeter"})",
                             R"({"id":1,"cmd":"uninstallApp","app":"rainmeter","confirm":false})",
                             R"({"id":1,"cmd":"uninstallApp","app":"rainmeter","confirm":"true"})",
                             R"({"id":1,"cmd":"uninstallApp","app":7,"confirm":true})",
                             R"({"id":1,"cmd":"restartToFirmware"})",
                             R"({"id":1,"cmd":"restartToFirmware","confirm":1})"}) {
        CHECK_FALSE(ok(line));
    }
    CHECK(removed.empty());
    CHECK(restarts == 0);

    CHECK(ok(R"({"id":1,"cmd":"uninstallApp","app":"rainmeter","confirm":true})"));
    CHECK_FALSE(ok(R"({"id":1,"cmd":"uninstallApp","app":"other","confirm":true})"));
    CHECK(ok(R"({"id":1,"cmd":"restartToFirmware","confirm":true})"));
    CHECK(removed == std::vector<std::string>{"rainmeter", "other"});
    CHECK(restarts == 1);
}

TEST_CASE("starting the engine changes no setting and creates no file") {
    TestEnv env;
    EngineService::Hooks h;
    h.nowMs = [] { return uint64_t{1}; };
    EngineService service(env.root(), env.dir, h);
    service.start();
    for (const SettingDef& d : settingDefs()) {
        if (d.kind == SettingKind::Registry) CHECK_FALSE(env.root().read(d)->present);
    }
    CHECK(env.system->values == FakeSystem{}.values);
    CHECK(std::filesystem::is_empty(env.dir));
}

TEST_CASE("a restore point is started once and its state is reported") {
    Fixture f;
    CHECK(f.send(R"({"id":1,"cmd":"getState"})").at("restorePoint") == "idle");
    CHECK(f.send(R"({"id":2,"cmd":"restorePoint","window":4242})").at("ok") == true);
    CHECK(f.restoreWindow == 4242);  // the UAC prompt belongs to the open window, so it is not hidden
    const json again = f.send(R"({"id":3,"cmd":"restorePoint"})");
    CHECK(again.at("ok") == false);
    CHECK(again.at("error") == "busy");
    CHECK(f.restoreStarts == 1);
    f.restoreState = "cancelled";
    CHECK(f.send(R"({"id":4,"cmd":"getState"})").at("restorePoint") == "cancelled");
}

TEST_CASE("a restore point that cannot start says so") {
    Fixture f;
    f.restoreStartWorks = false;
    const json reply = f.send(R"({"id":1,"cmd":"restorePoint"})");
    CHECK(reply.at("ok") == false);
    CHECK(reply.at("error") == "failed");
}
