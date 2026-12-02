#include <windows.h>

#include <doctest/doctest.h>

#include <nlohmann/json.hpp>

#include "engine_service.h"
#include "test_env.h"

using namespace wincust;
using nlohmann::json;

namespace {

struct Fixture {
    TestEnv env;
    uint64_t now = 1000;
    std::vector<std::wstring> prepared;
    bool previewMade = false;
    EngineService service{env.root(), env.dir, hooks()};

    Fixture() {
        env.system->texts[SettingKind::Wallpaper] = LR"(C:\saved\old.jpg)";
        service.start();
    }
    EngineService::Hooks hooks() {
        EngineService::Hooks h;
        h.nowMs = [this] { return now; };
        h.prepareWallpaper = [this](const std::wstring& path) -> std::optional<std::wstring> {
            prepared.push_back(path);
            if (!path.ends_with(L".jpg")) return std::nullopt;
            return LR"(C:\saved\picked.jpg)";
        };
        h.desktopPreview = [this] {
            previewMade = true;
            return json{{"ok", true}, {"version", 7}, {"aspect", 1.6}};
        };
        return h;
    }
    json send(const std::string& line) { return json::parse(service.handleMessage(line)); }
    std::wstring wallpaper() const { return env.system->texts.at(SettingKind::Wallpaper); }
};

}  // namespace

TEST_CASE("a chosen picture becomes the wallpaper and goes back without Keep") {
    Fixture f;
    const json reply = f.send(R"({"id":1,"cmd":"setWallpaper","path":"C:\\Users\\me\\Pictures\\sea.jpg"})");
    REQUIRE(reply.at("ok") == true);
    CHECK(reply.at("secondsLeft") == 15);
    CHECK(f.prepared == std::vector<std::wstring>{LR"(C:\Users\me\Pictures\sea.jpg)"});
    CHECK(f.wallpaper() == LR"(C:\saved\picked.jpg)");
    f.now += 15000;
    f.service.tick();
    CHECK(f.wallpaper() == LR"(C:\saved\old.jpg)");
}

TEST_CASE("a kept wallpaper is returned by Return everything") {
    Fixture f;
    f.send(R"({"id":1,"cmd":"setWallpaper","path":"C:\\a.jpg"})");
    REQUIRE(f.send(R"({"id":2,"cmd":"keep"})").at("ok") == true);
    CHECK(f.wallpaper() == LR"(C:\saved\picked.jpg)");
    REQUIRE(f.send(R"({"id":3,"cmd":"restoreAll"})").at("ok") == true);
    CHECK(f.wallpaper() == LR"(C:\saved\old.jpg)");
}

TEST_CASE("a file the engine does not accept changes nothing") {
    Fixture f;
    const json reply = f.send(R"({"id":1,"cmd":"setWallpaper","path":"C:\\virus.exe"})");
    CHECK(reply.at("ok") == false);
    CHECK(reply.at("error") == "badPicture");
    CHECK(f.wallpaper() == LR"(C:\saved\old.jpg)");
    for (const char* line : {R"({"id":1,"cmd":"setWallpaper"})", R"({"id":1,"cmd":"setWallpaper","path":7})"}) {
        CHECK(f.send(line).at("ok") == false);
    }
}

TEST_CASE("the wallpaper cannot be set through the normal apply") {
    Fixture f;
    CHECK(f.send(R"({"id":1,"cmd":"apply","values":{"desktop.wallpaper":1}})").at("ok") == false);
    CHECK_FALSE(f.send(R"({"id":1,"cmd":"getState"})").at("settings").contains("desktop.wallpaper"));
}

TEST_CASE("the desktop preview is made on request") {
    Fixture f;
    const json reply = f.send(R"({"id":1,"cmd":"desktopPreview"})");
    CHECK(f.previewMade);
    CHECK(reply.at("version") == 7);
    CHECK(reply.at("id") == 1);
}
