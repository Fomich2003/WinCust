#include <windows.h>

#include <doctest/doctest.h>

#include "accounts.h"
#include "advisor.h"
#include "bios_rules.h"

using namespace wincust;
using nlohmann::json;

namespace {

using Status = Advice::Status;

const json& rules() {
    static const json r = json::parse(kBiosRules);
    return r;
}

Status statusOf(const PcInfo& info, const std::string& id) {
    for (const Advice& a : advise(info, rules())) {
        if (a.id == id) return a.status;
    }
    FAIL("no advice for " << id);
    return Status::Unknown;
}

// One SMBIOS type 17 record followed by its (empty) string section.
std::vector<BYTE> module(WORD sizeField, WORD rated, WORD configured, BYTE length = 0x28, DWORD extended = 0) {
    std::vector<BYTE> r(length, 0);
    const auto word = [&](size_t at, WORD v) {
        if (at + 1 < r.size()) {
            r[at] = static_cast<BYTE>(v);
            r[at + 1] = static_cast<BYTE>(v >> 8);
        }
    };
    r[0] = 17;
    r[1] = length;
    word(0x0C, sizeField);
    word(0x15, rated);
    word(0x1C, static_cast<WORD>(extended));
    word(0x1E, static_cast<WORD>(extended >> 16));
    word(0x20, configured);
    r.insert(r.end(), {0, 0});
    return r;
}

std::vector<BYTE> join(std::initializer_list<std::vector<BYTE>> parts) {
    std::vector<BYTE> all;
    for (const auto& p : parts) all.insert(all.end(), p.begin(), p.end());
    return all;
}

}  // namespace

TEST_CASE("nothing known means every answer is unknown, never improve") {
    for (const Advice& a : advise(PcInfo{}, rules())) CHECK(a.status == Status::Unknown);
}

TEST_CASE("secure boot on is good, off can be improved") {
    PcInfo info;
    info.secureBoot = true;
    CHECK(statusOf(info, "secureBoot") == Status::Good);
    info.secureBoot = false;
    CHECK(statusOf(info, "secureBoot") == Status::Improve);
}

TEST_CASE("two modules at their rated speed are good") {
    PcInfo info;
    info.memory = std::vector<MemoryModule>{{8192, 3200, 3200}, {8192, 3200, 3200}};
    CHECK(statusOf(info, "memoryModules") == Status::Good);
    CHECK(statusOf(info, "memorySpeed") == Status::Good);
}

TEST_CASE("one module or a slower configured speed can be improved") {
    PcInfo info;
    info.memory = std::vector<MemoryModule>{{16384, 3600, 2133}};
    CHECK(statusOf(info, "memoryModules") == Status::Improve);
    CHECK(statusOf(info, "memorySpeed") == Status::Improve);
}

TEST_CASE("an unknown speed of one module makes the speed unknown") {
    PcInfo info;
    info.memory = std::vector<MemoryModule>{{8192, 3200, 3200}, {8192, 3200, std::nullopt}};
    CHECK(statusOf(info, "memorySpeed") == Status::Unknown);
}

TEST_CASE("rules without a source or with an unknown check are dropped") {
    const json bad = json::parse(R"([
        {"id":"a","check":"secureBootOn"},
        {"id":"b","check":"secureBootOn","source":""},
        {"id":"c","check":"secureBootOn","source":"http://example.com"},
        {"id":"d","check":"writeBios","source":"https://example.com"},
        {"check":"secureBootOn","source":"https://example.com"},
        7
    ])");
    CHECK(advise(PcInfo{}, bad).empty());
    CHECK(advise(PcInfo{}, json::object()).empty());
}

TEST_CASE("every shipped rule is usable") {
    CHECK(rules().size() == 3);
    CHECK(advise(PcInfo{}, rules()).size() == rules().size());
}

TEST_CASE("memory records: sizes, speeds, empty slots") {
    const auto tables = join({module(8192, 3200, 3200), module(0, 0, 0), module(0x7FFF, 4800, 4800, 0x28, 65536)});
    const auto memory = parseMemory(tables);
    REQUIRE(memory.has_value());
    REQUIRE(memory->size() == 2);
    CHECK(memory->at(0) == MemoryModule{8192, 3200, 3200});
    CHECK(memory->at(1) == MemoryModule{65536, 4800, 4800});
}

TEST_CASE("unknown speeds stay unknown") {
    const auto memory = parseMemory(module(8192, 0, 0xFFFF));
    REQUIRE(memory.has_value());
    CHECK(memory->at(0) == MemoryModule{8192, std::nullopt, std::nullopt});
}

TEST_CASE("an old short record has no configured speed") {
    const auto memory = parseMemory(module(4096, 1600, 1600, 0x1B));
    REQUIRE(memory.has_value());
    CHECK(memory->at(0) == MemoryModule{4096, 1600, std::nullopt});
}

TEST_CASE("malformed tables are refused without reading past the end") {
    CHECK_FALSE(parseMemory({}).has_value());
    const std::vector<BYTE> zeroLength = {17, 0, 0, 0, 0, 0};
    CHECK_FALSE(parseMemory(zeroLength).has_value());
    const std::vector<BYTE> tooLong = {17, 0xFF, 0, 0};
    CHECK_FALSE(parseMemory(tooLong).has_value());
    auto unterminated = module(8192, 3200, 3200);
    unterminated.resize(unterminated.size() - 1);
    CHECK_FALSE(parseMemory(unterminated).has_value());
}

TEST_CASE("reading this PC does not fail and reports nulls for missing facts") {
    const json info = toJson(readPcInfo());
    for (const char* key : {"manufacturer", "model", "board", "biosVersion", "biosDate", "cpu", "uefi", "secureBoot",
                            "refreshRate", "memory", "gpus"}) {
        CHECK(info.contains(key));
    }
}

TEST_CASE("exactly one account is the current one and it comes first") {
    const auto accounts = listAccounts();
    REQUIRE_FALSE(accounts.empty());
    CHECK(accounts.front().current);
    CHECK(std::count_if(accounts.begin(), accounts.end(), [](const Account& a) { return a.current; }) == 1);
}
