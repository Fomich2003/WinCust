#include <doctest/doctest.h>

#include <fstream>

#include "atomic_file.h"
#include "snapshot.h"
#include "test_env.h"

using namespace wincust;

namespace {
const SettingDef& alignment() { return *findSetting("taskbar.alignment"); }
}  // namespace

TEST_CASE("an absent value reads as absent and restore deletes it") {
    TestEnv env;
    const RegistryRoot root = env.root();
    const auto before = root.read(alignment());
    REQUIRE(before.has_value());
    CHECK_FALSE(before->present);

    REQUIRE(root.writeDword(alignment(), 0));
    CHECK(root.read(alignment())->present);

    REQUIRE(root.restore(alignment(), *before));
    const auto after = root.read(alignment());
    REQUIRE(after.has_value());
    CHECK_FALSE(after->present);
}

TEST_CASE("a DWORD is restored to its old value") {
    TestEnv env;
    const RegistryRoot root = env.root();
    REQUIRE(root.writeDword(alignment(), 1));
    const auto before = root.read(alignment());
    REQUIRE(before.has_value());
    REQUIRE(root.writeDword(alignment(), 0));
    REQUIRE(root.restore(alignment(), *before));
    CHECK(root.read(alignment()) == before);
}

TEST_CASE("a value of an unexpected type is restored byte for byte") {
    TestEnv env;
    const RegistryRoot root = env.root();
    const wchar_t text[] = L"odd";
    env.setRaw(alignment(), REG_SZ, text, sizeof(text));
    const auto before = root.read(alignment());
    REQUIRE(before.has_value());
    CHECK(before->type == REG_SZ);

    REQUIRE(root.writeDword(alignment(), 1));
    REQUIRE(root.restore(alignment(), *before));
    CHECK(root.read(alignment()) == before);
}

TEST_CASE("restoring an absent value that is already absent succeeds") {
    TestEnv env;
    CHECK(env.root().restore(alignment(), RegValue{}));
}

TEST_CASE("a snapshot survives a JSON round trip") {
    Snapshot s;
    s["taskbar.alignment"] = RegValue{};
    s["theme.apps"] = RegValue{true, REG_DWORD, {1, 0, 0, 0}};
    s["taskbar.search"] = RegValue{true, REG_SZ, {0x6f, 0x00, 0xff}};
    CHECK(snapshotFromJson(toJson(s)) == s);
}

TEST_CASE("malformed snapshots are rejected") {
    const auto accepted = [](const char* text) {
        return snapshotFromJson(nlohmann::json::parse(text)).has_value();
    };
    // Control: this shape is valid, so each case below fails only for its own defect.
    CHECK(accepted(R"({"taskbar.alignment":{"present":true,"type":4,"data":"01000000"}})"));

    CHECK_FALSE(accepted(R"([])"));
    CHECK_FALSE(accepted(R"({"taskbar.alignment":1})"));
    CHECK_FALSE(accepted(R"({"taskbar.alignment":{"present":"yes"}})"));
    CHECK_FALSE(accepted(R"({"taskbar.alignment":{"present":true,"type":4,"data":"0g000000"}})"));
    CHECK_FALSE(accepted(R"({"taskbar.alignment":{"present":true,"type":4,"data":"010"}})"));
    CHECK_FALSE(accepted(R"({"taskbar.alignment":{"present":true,"type":-1,"data":"01000000"}})"));
    CHECK_FALSE(accepted(R"({"taskbar.alignment":{"present":true,"type":4294967296,"data":"01000000"}})"));
    CHECK_FALSE(accepted(R"({"taskbar.alignment":{"present":true,"data":"01000000"}})"));
    CHECK_FALSE(accepted(R"({"not.a.setting":{"present":false}})"));
}

TEST_CASE("atomic write creates and replaces a file") {
    TestEnv env;
    const auto file = env.dir / "a.json";
    REQUIRE(writeFileAtomic(file, "one"));
    REQUIRE(writeFileAtomic(file, "two"));
    CHECK(readFile(file) == std::optional<std::string>("two"));
    int files = 0;
    for ([[maybe_unused]] const auto& e : std::filesystem::directory_iterator(env.dir)) ++files;
    CHECK(files == 1);  // no temp file left behind
}

TEST_CASE("atomic write keeps the old content when the target is locked") {
    TestEnv env;
    const auto file = env.dir / "a.json";
    REQUIRE(writeFileAtomic(file, "old"));
    const HANDLE lock = CreateFileW(file.c_str(), GENERIC_READ, 0, nullptr, OPEN_EXISTING, 0, nullptr);
    REQUIRE(lock != INVALID_HANDLE_VALUE);
    CHECK_FALSE(writeFileAtomic(file, "new"));
    CloseHandle(lock);
    CHECK(readFile(file) == std::optional<std::string>("old"));
}
