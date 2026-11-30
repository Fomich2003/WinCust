#pragma once
#include <windows.h>

#include <functional>
#include <optional>
#include <string>

namespace wincust {

// Blocking client of the engine pipe. Use from one thread.
class EngineClient {
public:
    struct Options {
        std::wstring pipe;
        std::function<bool()> startEngine;        // called when nobody listens
        std::function<bool(DWORD pid)> trusted;   // is this process really our engine?
        DWORD connectTimeoutMs = 5000;
    };

    explicit EngineClient(Options options);
    ~EngineClient();
    EngineClient(const EngineClient&) = delete;
    EngineClient& operator=(const EngineClient&) = delete;

    // Sends one line and returns the reply. nullopt when the engine cannot be reached or the line is not one line.
    // A request is never sent twice: after a lost reply nobody knows whether it was carried out.
    std::optional<std::string> request(const std::string& line);

private:
    bool connect();
    void close();
    std::optional<std::string> readLine();

    Options options_;
    HANDLE pipe_ = INVALID_HANDLE_VALUE;
    std::string buffer_;
};

}  // namespace wincust
