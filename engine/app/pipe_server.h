#pragma once
#include <windows.h>

#include <functional>
#include <string>
#include <thread>

namespace wincust {

// SID of the user this process runs as, empty on failure.
std::wstring currentUserSid();
// \\.\pipe\WinCust-<session id>-<user SID>, empty on failure.
std::wstring userPipeName();

// Serves one client at a time over a named pipe only the current user can open.
// Each line of the client is passed to the handler on the server thread; the result is sent back as one line.
class PipeServer {
public:
    using Handler = std::function<std::string(const std::string& line)>;

    // `left` is called on the server thread when a client is gone.
    PipeServer(std::wstring name, Handler handler, std::function<void()> left = [] {});
    ~PipeServer();
    PipeServer(const PipeServer&) = delete;
    PipeServer& operator=(const PipeServer&) = delete;

    // False when the name is taken, for example by another process pretending to be the engine.
    bool start();
    void stop();

private:
    void run();
    void serveClient();
    bool finishIo(BOOL started, OVERLAPPED& io, DWORD& bytes);
    bool writeLine(std::string line);

    std::wstring name_;
    Handler handler_;
    std::function<void()> left_;
    HANDLE pipe_ = INVALID_HANDLE_VALUE;
    HANDLE stopEvent_ = nullptr;
    HANDLE ioEvent_ = nullptr;
    std::thread thread_;
};

}  // namespace wincust
