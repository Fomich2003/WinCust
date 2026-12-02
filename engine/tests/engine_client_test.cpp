#include <windows.h>

#include <doctest/doctest.h>
#include <sddl.h>

#include <memory>

#include "engine_client.h"
#include "engine_service.h"
#include "pipe_server.h"

using namespace wincust;

namespace {

std::wstring clientPipeName() {
    static int counter = 0;
    return LR"(\\.\pipe\WinCustClientTest-)" + std::to_wstring(GetCurrentProcessId()) + L"-" + std::to_wstring(++counter);
}

EngineClient::Options options(const std::wstring& pipe) {
    EngineClient::Options o;
    o.pipe = pipe;
    o.startEngine = [] { return false; };
    o.trusted = [](DWORD pid) { return pid == GetCurrentProcessId(); };
    o.connectTimeoutMs = 2000;
    return o;
}

std::string echo(const std::string& line) { return "re:" + line; }

}  // namespace

TEST_CASE("requests get their replies") {
    const auto name = clientPipeName();
    PipeServer server(name, echo);
    REQUIRE(server.start());
    EngineClient client(options(name));
    CHECK(client.request("a") == std::optional<std::string>("re:a"));
    CHECK(client.request("b") == std::optional<std::string>("re:b"));
}

TEST_CASE("only a single short line is sent") {
    const auto name = clientPipeName();
    int calls = 0;
    PipeServer server(name, [&](const std::string& line) {
        ++calls;
        return line;
    });
    REQUIRE(server.start());
    EngineClient client(options(name));
    CHECK_FALSE(client.request("a\nb").has_value());
    CHECK_FALSE(client.request("a\r").has_value());
    CHECK_FALSE(client.request(std::string(kMaxMessageBytes + 1, 'a')).has_value());
    CHECK(calls == 0);
}

TEST_CASE("a server that is not our engine gets nothing") {
    const auto name = clientPipeName();
    int calls = 0;
    PipeServer server(name, [&](const std::string& line) {
        ++calls;
        return line;
    });
    REQUIRE(server.start());
    auto o = options(name);
    o.trusted = [](DWORD) { return false; };
    EngineClient client(std::move(o));
    CHECK_FALSE(client.request("a").has_value());
    CHECK(calls == 0);
    // The window can tell the user which other copy holds the pipe.
    CHECK(client.problem() == EngineClient::Problem::OtherCopy);
    CHECK(client.otherPid() == GetCurrentProcessId());
}

TEST_CASE("a pipe owned by someone else gets nothing") {
    // Only an elevated process may name Administrators as owner, so this runs fully on CI and is skipped elsewhere.
    const auto name = clientPipeName();
    PSECURITY_DESCRIPTOR sd = nullptr;
    REQUIRE(ConvertStringSecurityDescriptorToSecurityDescriptorW(L"O:BAD:(A;;GA;;;WD)", SDDL_REVISION_1, &sd, nullptr));
    SECURITY_ATTRIBUTES sa{sizeof(sa), sd, FALSE};
    const HANDLE pipe = CreateNamedPipeW(name.c_str(), PIPE_ACCESS_DUPLEX, PIPE_TYPE_BYTE, 1, 4096, 4096, 0, &sa);
    const DWORD error = GetLastError();
    LocalFree(sd);
    if (pipe == INVALID_HANDLE_VALUE) {
        MESSAGE("skipped, cannot set a foreign owner: " << error);
        return;
    }
    bool asked = false;
    auto o = options(name);
    o.trusted = [&](DWORD) {
        asked = true;
        return true;
    };
    EngineClient client(std::move(o));
    CHECK_FALSE(client.request("a").has_value());
    CHECK_FALSE(asked);
    DWORD waiting = 0;
    PeekNamedPipe(pipe, nullptr, 0, nullptr, &waiting, nullptr);
    CHECK(waiting == 0);  // nothing was sent
    CloseHandle(pipe);
}

TEST_CASE("a missing engine is started") {
    const auto name = clientPipeName();
    std::unique_ptr<PipeServer> server;
    auto o = options(name);
    int starts = 0;
    o.startEngine = [&] {
        ++starts;
        server = std::make_unique<PipeServer>(name, echo);
        return server->start();
    };
    EngineClient client(std::move(o));
    CHECK(client.request("a") == std::optional<std::string>("re:a"));
    CHECK(starts == 1);
}

TEST_CASE("when the engine cannot be started the request fails") {
    EngineClient client(options(clientPipeName()));
    CHECK_FALSE(client.request("a").has_value());
    CHECK(client.problem() == EngineClient::Problem::NoEngine);
}

TEST_CASE("after an engine restart the next request works again") {
    const auto name = clientPipeName();
    auto server = std::make_unique<PipeServer>(name, echo);
    REQUIRE(server->start());
    EngineClient client(options(name));
    REQUIRE(client.request("a").has_value());
    server.reset();
    server = std::make_unique<PipeServer>(name, echo);
    REQUIRE(server->start());

    auto reply = client.request("b");
    if (!reply) reply = client.request("b");  // the first one may only notice the lost connection
    CHECK(reply == std::optional<std::string>("re:b"));
}
