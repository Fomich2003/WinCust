#include <windows.h>

#include <doctest/doctest.h>
#include <sddl.h>

#include <string>

#include "apply.h"
#include "atomic_file.h"
#include "config.h"
#include "test_env.h"

using namespace wincust;

namespace {

const SettingDef& def(const char* id) { return *findSetting(id); }

struct Fixture {
    TestEnv env;
    int notified = 0;
    ApplyService service{env.root(), env.dir, [this] { ++notified; }};

    Fixture() {
        // alignment stays absent on purpose
        env.root().writeDword(def("theme.apps"), 1);
        env.root().writeDword(def("taskbar.search"), 2);
    }
    Snapshot current() const {
        Snapshot s;
        for (const SettingDef& d : settingDefs()) s[d.id] = env.root().read(d).value();
        return s;
    }
    DWORD dword(const char* id) const {
        const RegValue v = env.root().read(def(id)).value();
        REQUIRE(v.present);
        REQUIRE(v.data.size() == sizeof(DWORD));
        return *reinterpret_cast<const DWORD*>(v.data.data());
    }
    void setSecurity(const char* id, const wchar_t* sddl) const {
        PSECURITY_DESCRIPTOR sd = nullptr;
        REQUIRE(ConvertStringSecurityDescriptorToSecurityDescriptorW(sddl, SDDL_REVISION_1, &sd, nullptr));
        HKEY key = nullptr;
        REQUIRE(RegCreateKeyExW(HKEY_CURRENT_USER, (env.prefix + def(id).subkey).c_str(), 0, nullptr, 0, WRITE_DAC,
                                nullptr, &key, nullptr) == ERROR_SUCCESS);
        REQUIRE(RegSetKeySecurity(key, DACL_SECURITY_INFORMATION, sd) == ERROR_SUCCESS);
        RegCloseKey(key);
        LocalFree(sd);
    }
};

const std::map<std::string, DWORD> kThree = {{"taskbar.alignment", 0}, {"taskbar.search", 1}, {"theme.apps", 0}};

}  // namespace

TEST_CASE("an unknown id writes nothing, not even its valid neighbours") {
    Fixture f;
    const Snapshot before = f.current();
    const auto r = f.service.apply({{"taskbar.alignment", 0}, {"zzz.unknown", 1}});
    CHECK_FALSE(r.ok);
    CHECK(r.failedId == "zzz.unknown");
    CHECK(r.error == "unknownSetting");
    CHECK(f.current() == before);
    CHECK_FALSE(f.service.hasPending());
}

TEST_CASE("an out-of-range value writes nothing") {
    Fixture f;
    const Snapshot before = f.current();
    const auto r = f.service.apply({{"taskbar.alignment", 0}, {"theme.apps", 7}});
    CHECK_FALSE(r.ok);
    CHECK(r.failedId == "theme.apps");
    CHECK(r.error == "badValue");
    CHECK(f.current() == before);
}

TEST_CASE("apply writes the values, waits for confirmation and notifies") {
    Fixture f;
    REQUIRE(f.service.apply(kThree).ok);
    CHECK(f.dword("taskbar.alignment") == 0);
    CHECK(f.dword("taskbar.search") == 1);
    CHECK(f.dword("theme.apps") == 0);
    CHECK(f.service.hasPending());
    CHECK(f.notified == 1);
}

TEST_CASE("a failing write rolls back the values already written and names the setting") {
    Fixture f;
    const Snapshot before = f.current();
    f.setSecurity("taskbar.search", L"D:(D;;0x2;;;WD)(A;;KA;;;WD)");  // deny KEY_SET_VALUE
    const auto r = f.service.apply(kThree);
    f.setSecurity("taskbar.search", L"D:(A;;KA;;;WD)");
    CHECK_FALSE(r.ok);
    CHECK(r.failedId == "taskbar.search");
    CHECK(r.error == "writeFailed");
    CHECK(f.current() == before);
    CHECK_FALSE(f.service.hasPending());
}

TEST_CASE("undo returns everything, including absent values") {
    Fixture f;
    const Snapshot before = f.current();
    REQUIRE(f.service.apply(kThree).ok);
    CHECK(f.service.undo());
    CHECK(f.current() == before);
    CHECK_FALSE(f.service.hasPending());
}

TEST_CASE("after keep there is nothing to undo") {
    Fixture f;
    REQUIRE(f.service.apply(kThree).ok);
    REQUIRE(f.service.keep());
    const Snapshot kept = f.current();
    CHECK_FALSE(f.service.undo());
    CHECK(f.current() == kept);
}

TEST_CASE("a second apply is refused while one is waiting") {
    Fixture f;
    REQUIRE(f.service.apply(kThree).ok);
    const Snapshot waiting = f.current();
    const auto r = f.service.apply({{"theme.system", 0}});
    CHECK_FALSE(r.ok);
    CHECK(r.error == "pending");
    CHECK(f.current() == waiting);
}

TEST_CASE("restore goes back to the value before the first apply, not the second") {
    Fixture f;
    const Snapshot before = f.current();
    REQUIRE(f.service.apply({{"taskbar.search", 1}}).ok);
    REQUIRE(f.service.keep());
    REQUIRE(f.service.apply({{"taskbar.search", 3}, {"taskbar.alignment", 1}}).ok);
    REQUIRE(f.service.keep());
    const auto r = f.service.restoreOriginal(false);
    CHECK(r.done);
    CHECK(r.changedOutside.empty());
    CHECK(f.current() == before);
}

TEST_CASE("restore does not touch settings WinCust never changed") {
    Fixture f;
    REQUIRE(f.service.apply({{"taskbar.search", 1}}).ok);
    REQUIRE(f.service.keep());
    f.env.root().writeDword(def("theme.apps"), 0);  // the user, in Windows Settings
    REQUIRE(f.service.restoreOriginal(true).done);
    CHECK(f.dword("theme.apps") == 0);
    CHECK(f.dword("taskbar.search") == 2);
}

TEST_CASE("restore while an apply is waiting also undoes it") {
    Fixture f;
    const Snapshot before = f.current();
    REQUIRE(f.service.apply(kThree).ok);
    CHECK(f.service.restoreOriginal(false).done);
    CHECK(f.current() == before);
    CHECK_FALSE(f.service.hasPending());
}

TEST_CASE("a value changed outside is reported and left alone until allowed") {
    Fixture f;
    const Snapshot before = f.current();
    REQUIRE(f.service.apply(kThree).ok);
    REQUIRE(f.service.keep());
    f.env.root().writeDword(def("taskbar.search"), 0);

    const auto first = f.service.restoreOriginal(false);
    CHECK_FALSE(first.done);
    CHECK(first.changedOutside == std::vector<std::string>{"taskbar.search"});
    CHECK(f.dword("taskbar.search") == 0);
    CHECK(f.dword("theme.apps") == 1);  // the rest is restored

    CHECK(f.service.restoreOriginal(true).done);
    CHECK(f.current() == before);
}

TEST_CASE("after a full restore the next apply records a fresh original") {
    Fixture f;
    REQUIRE(f.service.apply({{"taskbar.search", 1}}).ok);
    REQUIRE(f.service.keep());
    REQUIRE(f.service.restoreOriginal(false).done);
    f.env.root().writeDword(def("taskbar.search"), 0);  // new wish of the user
    REQUIRE(f.service.apply({{"taskbar.search", 3}}).ok);
    REQUIRE(f.service.keep());
    REQUIRE(f.service.restoreOriginal(false).done);
    CHECK(f.dword("taskbar.search") == 0);
}

TEST_CASE("recover rolls back an unconfirmed apply of a previous run") {
    Fixture f;
    const Snapshot before = f.current();
    REQUIRE(f.service.apply(kThree).ok);
    ApplyService next(f.env.root(), f.env.dir, [] {});
    CHECK(next.recover());
    CHECK(f.current() == before);
    CHECK_FALSE(next.hasPending());
}

TEST_CASE("recover leaves a value the user changed after the crash") {
    Fixture f;
    REQUIRE(f.service.apply(kThree).ok);
    f.env.root().writeDword(def("taskbar.search"), 3);
    ApplyService next(f.env.root(), f.env.dir, [] {});
    CHECK(next.recover());
    CHECK(f.dword("taskbar.search") == 3);
    CHECK(f.dword("theme.apps") == 1);
}

TEST_CASE("recover with nothing pending does nothing") {
    Fixture f;
    const Snapshot before = f.current();
    CHECK(f.service.recover());
    CHECK(f.current() == before);
    CHECK(f.notified == 0);
}

TEST_CASE("a corrupt journal is set aside and nothing is written") {
    Fixture f;
    REQUIRE(f.service.apply(kThree).ok);
    const Snapshot waiting = f.current();
    REQUIRE(writeFileAtomic(f.env.dir / "pending.json", R"({"old":{"taskbar.sea)"));
    ApplyService next(f.env.root(), f.env.dir, [] {});
    CHECK_FALSE(next.recover());
    CHECK(f.current() == waiting);
    CHECK(std::filesystem::exists(f.env.dir / "pending.json.bad"));
    CHECK_FALSE(next.hasPending());
}

TEST_CASE("after a corrupt journal the original values are still restorable") {
    Fixture f;
    const Snapshot before = f.current();
    REQUIRE(f.service.apply(kThree).ok);
    REQUIRE(writeFileAtomic(f.env.dir / "pending.json", "garbage"));
    ApplyService next(f.env.root(), f.env.dir, [] {});
    CHECK_FALSE(next.recover());
    CHECK_FALSE(next.restoreOriginal(false).done);  // it cannot tell our values from the user's, so it asks
    CHECK(next.restoreOriginal(true).done);
    CHECK(f.current() == before);
}

TEST_CASE("a corrupt original snapshot blocks apply instead of being replaced") {
    Fixture f;
    const Snapshot before = f.current();
    REQUIRE(writeFileAtomic(f.env.dir / "original.json", "garbage"));
    const auto r = f.service.apply(kThree);
    CHECK_FALSE(r.ok);
    CHECK(r.error == "storage");
    CHECK(f.current() == before);
    CHECK(readFile(f.env.dir / "original.json") == std::optional<std::string>("garbage"));
}

TEST_CASE("when the journal cannot be saved nothing is written") {
    Fixture f;
    const Snapshot before = f.current();
    std::filesystem::create_directories(f.env.dir / "pending.json" / "x");  // a folder blocks the file
    const auto r = f.service.apply(kThree);
    CHECK_FALSE(r.ok);
    CHECK(r.error == "storage");
    CHECK(f.current() == before);
}

TEST_CASE("the process dying at any point leaves a state that recovers fully") {
    for (const std::string point :
         {"afterOriginal", "afterJournal", "afterFirstWrite", "afterAllWrites", "beforeKeep", "afterApplied"}) {
        CAPTURE(point);
        Fixture f;
        const Snapshot before = f.current();

        std::wstring cmd = L"\"" + std::wstring(CRASH_CHILD_PATH) + L"\" \"" + f.env.prefix + L"\\\" \"" +
                           f.env.dir.wstring() + L"\" " + std::wstring(point.begin(), point.end());
        STARTUPINFOW si{sizeof(si)};
        PROCESS_INFORMATION pi{};
        REQUIRE(CreateProcessW(nullptr, cmd.data(), nullptr, nullptr, FALSE, 0, nullptr, nullptr, &si, &pi));
        WaitForSingleObject(pi.hProcess, 20000);
        DWORD code = 0;
        GetExitCodeProcess(pi.hProcess, &code);
        CloseHandle(pi.hThread);
        CloseHandle(pi.hProcess);
        REQUIRE(code == 77);  // it really died at the requested point

        ApplyService next(f.env.root(), f.env.dir, [] {});
        CHECK(next.recover());
        CHECK(f.current() == before);
        CHECK_FALSE(next.hasPending());
    }
}

TEST_CASE("config defaults are all off") {
    TestEnv env;
    const Config c = Config::load(env.dir / "config.json");
    CHECK(c == Config{});
    CHECK_FALSE(c.clock.enabled);
    CHECK_FALSE(c.system.enabled);
    CHECK_FALSE(c.wizardDone);
    CHECK_FALSE(std::filesystem::exists(env.dir / "config.json"));
}

TEST_CASE("config round trip") {
    TestEnv env;
    Config c;
    c.language = "uk";
    c.wizardDone = true;
    c.clock = {true, -1500, 40, 84, false, true};
    c.system = {true, 12, 700};
    c.network = {true, 1, 2};
    c.disk = {true, 3, 4};
    c.battery = {true, 5, 6};
    c.music = {true, 7, 8};
    REQUIRE(c.save(env.dir / "config.json"));
    CHECK(Config::load(env.dir / "config.json") == c);
}

TEST_CASE("every widget can be placed and moved on its own") {
    Config c;
    int n = 0;
    for (const WidgetId id : kAllWidgets) {
        CHECK_FALSE(c.place(id).enabled);
        c.move(id, 10 + n, 20 + n);
        ++n;
    }
    CHECK(n == static_cast<int>(kWidgetCount));
    CHECK(c.clock.x == 10);
    CHECK(c.system.x == 11);
    CHECK(c.network.x == 12);
    CHECK(c.disk.x == 13);
    CHECK(c.battery.x == 14);
    CHECK(c.music.y == 25);
}

TEST_CASE("a corrupt config gives defaults and is kept as .bad") {
    TestEnv env;
    REQUIRE(writeFileAtomic(env.dir / "config.json", R"({"language":"uk","clo)"));
    CHECK(Config::load(env.dir / "config.json") == Config{});
    CHECK(std::filesystem::exists(env.dir / "config.json.bad"));
}

TEST_CASE("wrong types and out-of-range config values fall back safely") {
    TestEnv env;
    REQUIRE(writeFileAtomic(env.dir / "config.json",
                            R"({"language":"xx","wizardDone":"yes","clock":{"enabled":true,"size":5000,"x":"a"}})"));
    const Config c = Config::load(env.dir / "config.json");
    CHECK(c.language.empty());
    CHECK_FALSE(c.wizardDone);
    CHECK(c.clock.enabled);
    CHECK(c.clock.size == 96);
    CHECK(c.clock.x == 100);
}

TEST_CASE("every window language and the music choices are kept, unknown ones are not") {
    TestEnv env;
    for (const char* language : {"uk", "en", "pl", "de", "es", "fr"}) {
        Config c;
        c.language = language;
        c.musicOnline = true;
        c.musicCountry = "pl";
        c.restoreOffered = true;
        REQUIRE(c.save(env.dir / "config.json"));
        CHECK(Config::load(env.dir / "config.json") == c);
    }
    REQUIRE(writeFileAtomic(env.dir / "config.json", R"({"musicOnline":"yes","musicCountry":"../zz","restoreOffered":1})"));
    const Config c = Config::load(env.dir / "config.json");
    CHECK_FALSE(c.musicOnline);
    CHECK(c.musicCountry == "ua");
    CHECK_FALSE(c.restoreOffered);
}
