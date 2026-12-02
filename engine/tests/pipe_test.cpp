#include <windows.h>

#include <doctest/doctest.h>

#include <atomic>
#include <nlohmann/json.hpp>
#include <vector>

#include "atomic_file.h"
#include "engine_service.h"
#include "pipe_server.h"
#include "test_env.h"

using namespace wincust;
using nlohmann::json;

namespace {

std::wstring testPipeName() {
    static int counter = 0;
    return LR"(\\.\pipe\WinCustTest-)" + std::to_wstring(GetCurrentProcessId()) + L"-" + std::to_wstring(++counter);
}

class Client {
public:
    explicit Client(const std::wstring& name) {
        for (int i = 0; i < 200 && handle_ == INVALID_HANDLE_VALUE; ++i) {
            handle_ = CreateFileW(name.c_str(), GENERIC_READ | GENERIC_WRITE, 0, nullptr, OPEN_EXISTING, 0, nullptr);
            if (handle_ == INVALID_HANDLE_VALUE) Sleep(25);
        }
    }
    ~Client() { close(); }
    bool connected() const { return handle_ != INVALID_HANDLE_VALUE; }
    void close() {
        if (connected()) CloseHandle(handle_);
        handle_ = INVALID_HANDLE_VALUE;
    }
    bool write(const std::string& text) {
        DWORD n = 0;
        return WriteFile(handle_, text.data(), static_cast<DWORD>(text.size()), &n, nullptr) && n == text.size();
    }
    // Empty when the server closed the connection.
    std::string readLine() {
        for (;;) {
            const auto end = buffer_.find('\n');
            if (end != std::string::npos) {
                const std::string line = buffer_.substr(0, end);
                buffer_.erase(0, end + 1);
                return line;
            }
            char chunk[4096];
            DWORD n = 0;
            if (!ReadFile(handle_, chunk, sizeof(chunk), &n, nullptr) || n == 0) return {};
            buffer_.append(chunk, n);
        }
    }

private:
    HANDLE handle_ = INVALID_HANDLE_VALUE;
    std::string buffer_;
};

std::string echo(const std::string& line) { return "re:" + line; }

}  // namespace

TEST_CASE("the pipe name belongs to this user and session") {
    const std::wstring sid = currentUserSid();
    REQUIRE(sid.starts_with(L"S-1-"));
    CHECK(userPipeName().ends_with(L"-" + sid));
}

TEST_CASE("every line gets one reply, however the bytes are split") {
    const auto name = testPipeName();
    PipeServer server(name, echo);
    REQUIRE(server.start());
    Client client(name);
    REQUIRE(client.connected());
    REQUIRE(client.write("one\ntw"));
    CHECK(client.readLine() == "re:one");
    REQUIRE(client.write("o\nthree\n"));
    CHECK(client.readLine() == "re:two");
    CHECK(client.readLine() == "re:three");
}

TEST_CASE("a new client is served after the previous one left") {
    const auto name = testPipeName();
    PipeServer server(name, echo);
    REQUIRE(server.start());
    {
        Client first(name);
        REQUIRE(first.write("a\n"));
        CHECK(first.readLine() == "re:a");
    }
    Client second(name);
    REQUIRE(second.connected());
    REQUIRE(second.write("b\n"));
    CHECK(second.readLine() == "re:b");
}

TEST_CASE("a line without an end is cut off and the client is dropped") {
    const auto name = testPipeName();
    int calls = 0;
    PipeServer server(name, [&](const std::string&) {
        ++calls;
        return std::string("x");
    });
    REQUIRE(server.start());
    Client client(name);
    client.write(std::string(kMaxMessageBytes + 4096, 'a'));
    CHECK(client.readLine().empty());
    CHECK(calls == 0);

    Client next(name);  // and the server is still alive
    REQUIRE(next.connected());
    REQUIRE(next.write("ok\n"));
    CHECK(next.readLine() == "x");
}

TEST_CASE("the server notices that a client left") {
    const auto name = testPipeName();
    std::atomic<int> left = 0;
    PipeServer server(name, echo, [&] { ++left; });
    REQUIRE(server.start());
    {
        Client client(name);
        REQUIRE(client.write("a\n"));
        CHECK(client.readLine() == "re:a");
        CHECK(left == 0);
    }
    for (int i = 0; i < 100 && left == 0; ++i) Sleep(20);
    CHECK(left == 1);
}

TEST_CASE("a taken name is refused") {
    const auto name = testPipeName();
    PipeServer first(name, echo);
    REQUIRE(first.start());
    PipeServer second(name, echo);
    CHECK_FALSE(second.start());
}

TEST_CASE("stop returns while a client is connected and silent") {
    const auto name = testPipeName();
    PipeServer server(name, echo);
    REQUIRE(server.start());
    Client client(name);
    REQUIRE(client.connected());
    server.stop();
    CHECK(client.readLine().empty());
}

namespace {

struct Found {
    DWORD pid;
    std::vector<HWND> windows;
};

BOOL CALLBACK collectWidget(HWND window, LPARAM out) {
    auto* found = reinterpret_cast<Found*>(out);
    DWORD pid = 0;
    wchar_t name[64] = L"";
    GetWindowThreadProcessId(window, &pid);
    GetClassNameW(window, name, ARRAYSIZE(name));
    if (pid == found->pid && wcscmp(name, L"WinCustWidget") == 0) found->windows.push_back(window);
    return TRUE;
}

}  // namespace

TEST_CASE("enabled widgets get windows that let clicks through and never take focus") {
    TestEnv env;
    REQUIRE(writeFileAtomic(env.dir / "config.json", R"({"clock":{"enabled":true},"system":{"enabled":true},"network":{"enabled":true},"disk":{"enabled":true},"battery":{"enabled":true},"music":{"enabled":true},"notes":{"enabled":true},"countdown":{"enabled":true},"calendar":{"enabled":true}})"));
    const auto name = testPipeName();
    std::wstring cmd = L"\"" + std::wstring(ENGINE_TEST_HOST_PATH) + L"\" \"" + env.prefix + L"\\\" \"" +
                       env.dir.wstring() + L"\" " + name + L" 1500";
    STARTUPINFOW si{sizeof(si)};
    PROCESS_INFORMATION pi{};
    REQUIRE(CreateProcessW(nullptr, cmd.data(), nullptr, nullptr, FALSE, 0, nullptr, nullptr, &si, &pi));
    Client client(name);
    CHECK(client.connected());

    Found found{pi.dwProcessId, {}};
    for (int i = 0; i < 100 && found.windows.size() < 9; ++i) {
        Sleep(50);
        found.windows.clear();
        EnumWindows(collectWidget, reinterpret_cast<LPARAM>(&found));
    }
    CHECK(found.windows.size() == 9);
    for (const HWND window : found.windows) {
        const LONG_PTR style = GetWindowLongPtrW(window, GWL_EXSTYLE);
        CHECK((style & WS_EX_TRANSPARENT) != 0);
        CHECK((style & WS_EX_NOACTIVATE) != 0);
        CHECK((style & WS_EX_TOOLWINDOW) != 0);
        CHECK((style & WS_EX_TOPMOST) == 0);
    }

    // Turning them off removes the windows.
    CHECK(client.write("{\"id\":1,\"cmd\":\"setConfig\",\"config\":{}}\n"));
    for (int i = 0; i < 100 && !found.windows.empty(); ++i) {
        Sleep(50);
        found.windows.clear();
        EnumWindows(collectWidget, reinterpret_cast<LPARAM>(&found));
    }
    CHECK(found.windows.empty());

    TerminateProcess(pi.hProcess, 0);
    WaitForSingleObject(pi.hProcess, 5000);
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
}

TEST_CASE("the engine process rolls back after the client is gone") {
    TestEnv env;
    const SettingDef& apps = *findSetting("theme.apps");
    REQUIRE(env.root().writeDword(apps, 1));
    const auto before = env.root().read(apps);
    const auto name = testPipeName();

    std::wstring cmd = L"\"" + std::wstring(ENGINE_TEST_HOST_PATH) + L"\" \"" + env.prefix + L"\\\" \"" +
                       env.dir.wstring() + L"\" " + name + L" 1500";
    STARTUPINFOW si{sizeof(si)};
    PROCESS_INFORMATION pi{};
    REQUIRE(CreateProcessW(nullptr, cmd.data(), nullptr, nullptr, FALSE, 0, nullptr, nullptr, &si, &pi));

    {
        Client client(name);
        REQUIRE(client.connected());
        REQUIRE(client.write("{\"id\":1,\"cmd\":\"apply\",\"values\":{\"theme.apps\":0}}\n"));
        const json reply = json::parse(client.readLine(), nullptr, false);
        CHECK(reply.value("ok", false));
        CHECK(env.root().read(apps) != before);
    }

    bool restored = false;
    for (int i = 0; i < 200 && !restored; ++i) {
        Sleep(50);
        restored = env.root().read(apps) == before;
    }
    CHECK(restored);

    TerminateProcess(pi.hProcess, 0);
    WaitForSingleObject(pi.hProcess, 5000);
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
}
