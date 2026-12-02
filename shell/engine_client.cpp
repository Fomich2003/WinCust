#include "engine_client.h"

#include <aclapi.h>
#include <sddl.h>

#include <utility>

#include "engine_service.h"
#include "pipe_server.h"

namespace wincust {

namespace {

// Another user can run the same engine program, but cannot create a pipe that is owned by us.
bool ownedByCurrentUser(HANDLE pipe) {
    const std::wstring expected = currentUserSid();
    PSID owner = nullptr;
    PSECURITY_DESCRIPTOR descriptor = nullptr;
    if (expected.empty() || GetSecurityInfo(pipe, SE_KERNEL_OBJECT, OWNER_SECURITY_INFORMATION, &owner, nullptr, nullptr,
                                            nullptr, &descriptor) != ERROR_SUCCESS) {
        return false;
    }
    LPWSTR text = nullptr;
    const bool same = owner && ConvertSidToStringSidW(owner, &text) && expected == text;
    if (text) LocalFree(text);
    LocalFree(descriptor);
    return same;
}

}  // namespace

EngineClient::EngineClient(Options options) : options_(std::move(options)) {}

EngineClient::~EngineClient() {
    close();
}

void EngineClient::close() {
    if (pipe_ != INVALID_HANDLE_VALUE) CloseHandle(std::exchange(pipe_, INVALID_HANDLE_VALUE));
    buffer_.clear();
}

bool EngineClient::connect() {
    if (pipe_ != INVALID_HANDLE_VALUE) return true;
    const ULONGLONG deadline = GetTickCount64() + options_.connectTimeoutMs;
    bool started = false;
    for (;;) {
        // SECURITY_IDENTIFICATION: the server may see who we are but cannot act as us.
        pipe_ = CreateFileW(options_.pipe.c_str(), GENERIC_READ | GENERIC_WRITE, 0, nullptr, OPEN_EXISTING,
                            SECURITY_SQOS_PRESENT | SECURITY_IDENTIFICATION, nullptr);
        if (pipe_ != INVALID_HANDLE_VALUE) break;
        if (GetLastError() == ERROR_FILE_NOT_FOUND && !started) {
            if (!options_.startEngine()) {
                problem_ = Problem::NoEngine;
                return false;
            }
            started = true;
        }
        if (GetTickCount64() >= deadline) {
            problem_ = Problem::NoEngine;
            return false;
        }
        Sleep(50);
    }
    ULONG pid = 0;
    if (!ownedByCurrentUser(pipe_) || !GetNamedPipeServerProcessId(pipe_, &pid) || !options_.trusted(pid)) {
        problem_ = Problem::OtherCopy;
        otherPid_ = pid;
        close();
        return false;
    }
    return true;
}

std::optional<std::string> EngineClient::request(const std::string& line) {
    if (line.size() >= kMaxMessageBytes || line.find_first_of("\r\n") != std::string::npos) return std::nullopt;
    problem_ = Problem::None;
    if (!connect()) return std::nullopt;

    const std::string message = line + "\n";
    DWORD written = 0;
    if (!WriteFile(pipe_, message.data(), static_cast<DWORD>(message.size()), &written, nullptr) ||
        written != message.size()) {
        problem_ = Problem::Lost;
        close();
        return std::nullopt;
    }
    auto reply = readLine();
    if (!reply) {
        problem_ = Problem::Lost;
        close();
    }
    return reply;
}

std::optional<std::string> EngineClient::readLine() {
    for (;;) {
        const size_t end = buffer_.find('\n');
        if (end != std::string::npos) {
            std::string line = buffer_.substr(0, end);
            buffer_.erase(0, end + 1);
            return line;
        }
        char chunk[4096];
        DWORD read = 0;
        if (!ReadFile(pipe_, chunk, sizeof(chunk), &read, nullptr) || read == 0) return std::nullopt;
        buffer_.append(chunk, read);
        if (buffer_.size() > 16 * kMaxMessageBytes) return std::nullopt;
    }
}

}  // namespace wincust
