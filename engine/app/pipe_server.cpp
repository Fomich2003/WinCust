#include "pipe_server.h"

#include <sddl.h>

#include <utility>
#include <vector>

#include "engine_service.h"

namespace wincust {

std::wstring currentUserSid() {
    HANDLE token = nullptr;
    if (!OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &token)) return {};
    DWORD size = 0;
    GetTokenInformation(token, TokenUser, nullptr, 0, &size);
    std::vector<BYTE> buffer(size);
    std::wstring sid;
    if (size > 0 && GetTokenInformation(token, TokenUser, buffer.data(), size, &size)) {
        LPWSTR text = nullptr;
        if (ConvertSidToStringSidW(reinterpret_cast<const TOKEN_USER*>(buffer.data())->User.Sid, &text)) {
            sid = text;
            LocalFree(text);
        }
    }
    CloseHandle(token);
    return sid;
}

std::wstring userPipeName() {
    const std::wstring sid = currentUserSid();
    DWORD session = 0;
    if (sid.empty() || !ProcessIdToSessionId(GetCurrentProcessId(), &session)) return {};
    return LR"(\\.\pipe\WinCust-)" + std::to_wstring(session) + L"-" + sid;
}

PipeServer::PipeServer(std::wstring name, Handler handler, std::function<void()> left)
    : name_(std::move(name)), handler_(std::move(handler)), left_(std::move(left)) {}

PipeServer::~PipeServer() {
    stop();
}

bool PipeServer::start() {
    const std::wstring sid = currentUserSid();
    if (sid.empty() || name_.empty()) return false;

    PSECURITY_DESCRIPTOR sd = nullptr;
    // The owner is named too: the client checks it, and only this user can create a pipe owned by this user.
    const std::wstring sddl = L"O:" + sid + L"D:P(A;;GA;;;" + sid + L")";
    if (!ConvertStringSecurityDescriptorToSecurityDescriptorW(sddl.c_str(), SDDL_REVISION_1, &sd, nullptr)) return false;
    SECURITY_ATTRIBUTES sa{sizeof(sa), sd, FALSE};
    pipe_ = CreateNamedPipeW(name_.c_str(), PIPE_ACCESS_DUPLEX | FILE_FLAG_OVERLAPPED | FILE_FLAG_FIRST_PIPE_INSTANCE,
                             PIPE_TYPE_BYTE | PIPE_READMODE_BYTE | PIPE_WAIT | PIPE_REJECT_REMOTE_CLIENTS, 1, 64 * 1024,
                             64 * 1024, 0, &sa);
    LocalFree(sd);
    if (pipe_ == INVALID_HANDLE_VALUE) return false;

    stopEvent_ = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    ioEvent_ = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    if (!stopEvent_ || !ioEvent_) {
        stop();
        return false;
    }
    thread_ = std::thread([this] { run(); });
    return true;
}

void PipeServer::stop() {
    if (stopEvent_) SetEvent(stopEvent_);
    if (thread_.joinable()) thread_.join();
    if (pipe_ != INVALID_HANDLE_VALUE) CloseHandle(std::exchange(pipe_, INVALID_HANDLE_VALUE));
    if (stopEvent_) CloseHandle(std::exchange(stopEvent_, nullptr));
    if (ioEvent_) CloseHandle(std::exchange(ioEvent_, nullptr));
}

void PipeServer::run() {
    while (WaitForSingleObject(stopEvent_, 0) == WAIT_TIMEOUT) {
        OVERLAPPED io{};
        io.hEvent = ioEvent_;
        ResetEvent(ioEvent_);
        DWORD bytes = 0;
        const BOOL connected = ConnectNamedPipe(pipe_, &io);
        const bool served = connected || GetLastError() == ERROR_PIPE_CONNECTED || finishIo(FALSE, io, bytes);
        if (served) {
            serveClient();
            left_();
        }
        DisconnectNamedPipe(pipe_);
        // A pipe that keeps failing must not burn CPU: wait a moment, or leave at once when stopping.
        if (!served) WaitForSingleObject(stopEvent_, 250);
    }
}

// Waits for an overlapped call, giving up when the server is asked to stop.
bool PipeServer::finishIo(BOOL started, OVERLAPPED& io, DWORD& bytes) {
    if (!started && GetLastError() != ERROR_IO_PENDING) return false;
    const HANDLE events[] = {stopEvent_, io.hEvent};
    if (WaitForMultipleObjects(2, events, FALSE, INFINITE) == WAIT_OBJECT_0) {
        CancelIoEx(pipe_, &io);
        GetOverlappedResult(pipe_, &io, &bytes, TRUE);  // the buffer must stay valid until the cancel is done
        return false;
    }
    return GetOverlappedResult(pipe_, &io, &bytes, TRUE) != FALSE;
}

void PipeServer::serveClient() {
    std::string pending;
    char chunk[4096];
    for (;;) {
        OVERLAPPED io{};
        io.hEvent = ioEvent_;
        ResetEvent(ioEvent_);
        DWORD bytes = 0;
        if (!finishIo(ReadFile(pipe_, chunk, sizeof(chunk), nullptr, &io), io, bytes) || bytes == 0) return;
        pending.append(chunk, bytes);

        size_t end = 0;
        while ((end = pending.find('\n')) != std::string::npos) {
            const std::string line = pending.substr(0, end);
            pending.erase(0, end + 1);
            if (!writeLine(handler_(line))) return;
        }
        if (pending.size() > kMaxMessageBytes) return;
    }
}

bool PipeServer::writeLine(std::string line) {
    line.push_back('\n');
    size_t sent = 0;
    while (sent < line.size()) {
        OVERLAPPED io{};
        io.hEvent = ioEvent_;
        ResetEvent(ioEvent_);
        DWORD bytes = 0;
        const BOOL started = WriteFile(pipe_, line.data() + sent, static_cast<DWORD>(line.size() - sent), nullptr, &io);
        if (!finishIo(started, io, bytes) || bytes == 0) return false;
        sent += bytes;
    }
    return true;
}

}  // namespace wincust
