#include <windows.h>

#include <doctest/doctest.h>

#include <nlohmann/json.hpp>

#include "atomic_file.h"
#include "engine_service.h"
#include "profiles.h"
#include "test_env.h"

using namespace wincust;
using nlohmann::json;

namespace {

struct Fixture {
    TestEnv env;
    uint64_t now = 1000;
    std::vector<std::string> active;
    EngineService service{env.root(), env.dir, hooks()};

    Fixture() { service.start(); }
    EngineService::Hooks hooks() {
        EngineService::Hooks h;
        h.nowMs = [this] { return now; };
        h.profileChanged = [this](const std::string& id) { active.push_back(id); };
        return h;
    }
    json send(const std::string& line) { return json::parse(service.handleMessage(line)); }
    json choose(const char* id) { return send(std::string(R"({"id":1,"cmd":"applyProfile","profile":")") + id + "\"}"); }
    bool keep() { return send(R"({"id":2,"cmd":"keep"})").at("ok"); }
    std::string current() { return send(R"({"id":3,"cmd":"profiles"})").at("active"); }
    Snapshot all() const {
        Snapshot s;
        for (const SettingDef& d : settingDefs()) s[d.id] = env.root().read(d).value();
        return s;
    }
    DWORD system(SettingKind kind) const { return env.system->values.at(kind); }
};

}  // namespace

TEST_CASE("profiles use only allowed settings and values") {
    for (const Profile& p : profileDefs()) {
        for (const auto& [id, value] : p.values) {
            const SettingDef* def = findSetting(id);
            REQUIRE(def != nullptr);
            CHECK(isValid(*def, value));
        }
    }
    CHECK(findProfile("standard") == nullptr);
}

TEST_CASE("games changes the PC, and standard returns it exactly, absent values included") {
    Fixture f;
    const Snapshot before = f.all();
    REQUIRE(f.choose("games").at("ok") == true);
    CHECK(f.system(SettingKind::PowerMode) == 1);
    CHECK(f.system(SettingKind::ClientAnimation) == 0);
    CHECK(f.env.root().read(*findSetting("game.mode"))->present);
    CHECK(f.current() == "standard");  // not kept yet
    REQUIRE(f.keep());
    CHECK(f.current() == "games");

    REQUIRE(f.choose("standard").at("ok") == true);
    REQUIRE(f.keep());
    CHECK(f.current() == "standard");
    CHECK(f.all() == before);
    CHECK(f.active == std::vector<std::string>{"games", "standard"});
}

TEST_CASE("a profile that is not kept is rolled back and not remembered") {
    Fixture f;
    const Snapshot before = f.all();
    REQUIRE(f.choose("games").at("secondsLeft") == 15);
    f.now += 15000;
    f.service.tick();
    CHECK(f.all() == before);
    CHECK(f.current() == "standard");
    CHECK(f.active.empty());
}

TEST_CASE("a rolled back profile is not saved by a later keep of something else") {
    Fixture f;
    REQUIRE(f.choose("games").at("ok") == true);
    REQUIRE(f.send(R"({"id":1,"cmd":"undo"})").at("ok") == true);
    REQUIRE(f.send(R"({"id":1,"cmd":"apply","values":{"theme.apps":0}})").at("ok") == true);
    REQUIRE(f.keep());
    CHECK(f.current() == "standard");
}

TEST_CASE("switching between profiles keeps the first original") {
    Fixture f;
    const Snapshot before = f.all();
    f.choose("games");
    REQUIRE(f.keep());
    f.choose("work");
    REQUIRE(f.keep());
    CHECK(f.current() == "work");
    CHECK(f.system(SettingKind::PowerMode) == 0);
    CHECK(f.system(SettingKind::ClientAnimation) == 1);  // games turned it off, work has no wish
    f.choose("standard");
    if (f.send(R"({"id":1,"cmd":"getState"})").at("pending") == true) REQUIRE(f.keep());
    CHECK(f.current() == "standard");
    CHECK(f.all() == before);
}

TEST_CASE("standard leaves alone what the user changed while a profile was on") {
    Fixture f;
    f.choose("games");
    REQUIRE(f.keep());
    f.env.system->values[SettingKind::PowerMode] = 2;  // the user, in Windows Settings
    f.choose("standard");
    REQUIRE(f.keep());
    CHECK(f.system(SettingKind::PowerMode) == 2);
    CHECK(f.system(SettingKind::ClientAnimation) == 1);
}

TEST_CASE("a setting this PC does not have is left out") {
    Fixture f;
    f.env.system->broken.insert(SettingKind::PowerMode);
    REQUIRE(f.choose("games").at("ok") == true);
    REQUIRE(f.keep());
    CHECK(f.system(SettingKind::ClientAnimation) == 0);
    REQUIRE(f.choose("standard").at("ok") == true);
}

TEST_CASE("the active profile survives a restart of the engine") {
    Fixture f;
    const Snapshot before = f.all();
    f.choose("games");
    REQUIRE(f.keep());
    EngineService next(f.env.root(), f.env.dir, f.hooks());
    next.start();
    CHECK(next.activeProfile() == "games");
    CHECK(json::parse(next.handleMessage(R"({"id":1,"cmd":"applyProfile","profile":"standard"})")).at("ok") == true);
    CHECK(json::parse(next.handleMessage(R"({"id":2,"cmd":"keep"})")).at("ok") == true);
    CHECK(f.all() == before);
}

TEST_CASE("return everything also ends the profile") {
    Fixture f;
    const Snapshot before = f.all();
    f.choose("games");
    REQUIRE(f.keep());
    CHECK(f.send(R"({"id":1,"cmd":"restoreAll"})").at("ok") == true);
    CHECK(f.all() == before);
    CHECK(f.current() == "standard");
}

TEST_CASE("bad profile requests change nothing") {
    Fixture f;
    const Snapshot before = f.all();
    for (const char* line : {R"({"id":1,"cmd":"applyProfile"})", R"({"id":1,"cmd":"applyProfile","profile":7})",
                             R"({"id":1,"cmd":"applyProfile","profile":"turbo"})",
                             R"({"id":1,"cmd":"applyProfile","profile":"standard"})"}) {
        CHECK(f.send(line).at("ok") == false);
    }
    CHECK(f.all() == before);
}

TEST_CASE("the list shows what each profile would change now") {
    Fixture f;
    const json list = f.send(R"({"id":1,"cmd":"profiles"})").at("profiles");
    const auto games = std::find_if(list.begin(), list.end(), [](const json& p) { return p.at("id") == "games"; });
    REQUIRE(games != list.end());
    CHECK(games->at("changes").at("power.acMode") == json({{"from", 0}, {"to", 1}}));
    CHECK(games->at("changes").at("game.mode") == json({{"from", nullptr}, {"to", 1}}));
    const auto standard = std::find_if(list.begin(), list.end(), [](const json& p) { return p.at("id") == "standard"; });
    REQUIRE(standard != list.end());
    CHECK(standard->at("changes").empty());
}

TEST_CASE("a broken profile file means standard and is kept as .bad") {
    TestEnv env;
    REQUIRE(writeFileAtomic(env.dir / "profile.json", R"({"active":"games","ba)"));
    const ProfileState state = ProfileState::load(env.dir / "profile.json");
    CHECK(state.active == "standard");
    CHECK(std::filesystem::exists(env.dir / "profile.json.bad"));
}

TEST_CASE("system settings are applied and rolled back like registry values") {
    Fixture f;
    const Snapshot before = f.all();
    REQUIRE(f.send(R"({"id":1,"cmd":"apply","values":{"anim.minimize":0,"visual.shadow":0,"theme.apps":0}})").at("ok") == true);
    CHECK(f.system(SettingKind::MinimizeAnimation) == 0);
    f.now += 15000;
    f.service.tick();
    CHECK(f.all() == before);
}

TEST_CASE("a setting that cannot be read is reported as not available and refused") {
    Fixture f;
    f.env.system->broken.insert(SettingKind::PowerMode);
    const json state = f.send(R"({"id":1,"cmd":"getState"})").at("settings");
    CHECK(state.at("power.acMode").at("available") == false);
    CHECK(state.at("anim.client").at("available") == true);
    CHECK(state.at("game.mode").at("available") == true);  // absent is fine, it just was never set
    CHECK(f.send(R"({"id":1,"cmd":"apply","values":{"power.acMode":1}})").at("error") == "readFailed");
}
