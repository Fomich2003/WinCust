#include "restore_point.h"

#include <windows.h>
#include <objbase.h>
#include <shellapi.h>

#include <thread>

#include "restore_point_command.h"

namespace wincust {

namespace {

std::wstring systemDir() {
    wchar_t dir[MAX_PATH] = L"";
    const UINT length = GetSystemDirectoryW(dir, MAX_PATH);
    return length > 0 && length < MAX_PATH ? std::wstring(dir, length) : std::wstring();
}

const char* stateOf(DWORD code) {
    return code == 0 ? "done" : code == 3 ? "off" : "failed";
}

}  // namespace

int runRestorePointNow() {
    const std::wstring dir = systemDir();
    if (dir.empty()) return 1;
    const std::wstring program = restorePointProgram(dir);
    std::wstring command = L"\"" + program + L"\" " + restorePointArguments();
    STARTUPINFOW startup{sizeof(startup)};
    PROCESS_INFORMATION process{};
    if (!CreateProcessW(program.c_str(), command.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr,
                        dir.c_str(), &startup, &process)) {
        return 1;
    }
    WaitForSingleObject(process.hProcess, INFINITE);
    DWORD code = 1;
    GetExitCodeProcess(process.hProcess, &code);
    CloseHandle(process.hThread);
    CloseHandle(process.hProcess);
    return static_cast<int>(code);
}

bool RestorePointRunner::start(uint64_t window) {
    {
        std::lock_guard lock(mutex_);
        if (state_ == "waiting") return false;
        state_ = "waiting";
    }
    // The UAC prompt and the restore point can take a while: never on the pipe or window thread.
    std::thread([this, window] {
        const HRESULT com = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
        const std::wstring dir = systemDir();
        const std::wstring program = restorePointProgram(dir);
        const std::wstring args = restorePointArguments();
        SHELLEXECUTEINFOW info{sizeof(info)};
        info.fMask = SEE_MASK_NOCLOSEPROCESS | SEE_MASK_NOASYNC;
        info.hwnd = IsWindow(reinterpret_cast<HWND>(window)) ? reinterpret_cast<HWND>(window) : nullptr;
        info.lpVerb = L"runas";
        info.lpFile = program.c_str();
        info.lpParameters = args.c_str();
        info.lpDirectory = dir.c_str();
        info.nShow = SW_HIDE;
        if (dir.empty()) {
            finish("failed");
        } else if (!ShellExecuteExW(&info) || !info.hProcess) {
            finish(GetLastError() == ERROR_CANCELLED ? "cancelled" : "failed");
        } else {
            WaitForSingleObject(info.hProcess, INFINITE);
            DWORD code = 1;
            GetExitCodeProcess(info.hProcess, &code);
            CloseHandle(info.hProcess);
            finish(stateOf(code));
        }
        if (SUCCEEDED(com)) CoUninitialize();
    }).detach();
    return true;
}

void RestorePointRunner::finish(const char* state) {
    std::lock_guard lock(mutex_);
    state_ = state;
}

std::string RestorePointRunner::state() const {
    std::lock_guard lock(mutex_);
    return state_;
}

}  // namespace wincust
