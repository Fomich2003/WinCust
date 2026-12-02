#include "restore_point.h"

#include <windows.h>
#include <objbase.h>
#include <shellapi.h>
#include <srrestoreptapi.h>

#include <filesystem>
#include <thread>

namespace wincust {

namespace {

using SetRestorePoint = BOOL(WINAPI*)(PRESTOREPOINTINFOW, PSTATEMGRSTATUS);

std::wstring ownExe() {
    std::wstring self(32768, L'\0');
    self.resize(GetModuleFileNameW(nullptr, self.data(), static_cast<DWORD>(self.size())));
    return self;
}

}  // namespace

// Follows Microsoft's "Calling SRSetRestorePoint" sample.
int createRestorePoint() {
    const HRESULT com = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    if (FAILED(com)) return kRestorePointFailed;
    // System Restore calls back into this process; it needs at least impersonate-level access.
    CoInitializeSecurity(nullptr, -1, nullptr, nullptr, RPC_C_AUTHN_LEVEL_PKT_PRIVACY, RPC_C_IMP_LEVEL_IMPERSONATE,
                         nullptr, EOAC_DYNAMIC_CLOAKING | EOAC_NO_CUSTOM_MARSHAL, nullptr);

    int result = kRestorePointOff;
    if (const HMODULE library = LoadLibraryExW(L"srclient.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32)) {
        const auto set = reinterpret_cast<SetRestorePoint>(GetProcAddress(library, "SRSetRestorePointW"));
        if (set) {
            RESTOREPOINTINFOW info{};
            info.dwEventType = BEGIN_SYSTEM_CHANGE;
            info.dwRestorePtType = MODIFY_SETTINGS;
            wcscpy_s(info.szDescription, L"WinCust");
            STATEMGRSTATUS status{};
            if (set(&info, &status)) {
                info.dwEventType = END_SYSTEM_CHANGE;
                info.llSequenceNumber = status.llSequenceNumber;
                result = set(&info, &status) ? kRestorePointDone : kRestorePointFailed;
            } else {
                result = status.nStatus == ERROR_SERVICE_DISABLED ? kRestorePointOff : kRestorePointFailed;
            }
        }
        FreeLibrary(library);
    }
    CoUninitialize();
    return result;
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
        const std::wstring exe = ownExe();
        SHELLEXECUTEINFOW info{sizeof(info)};
        info.fMask = SEE_MASK_NOCLOSEPROCESS | SEE_MASK_NOASYNC;
        info.hwnd = IsWindow(reinterpret_cast<HWND>(window)) ? reinterpret_cast<HWND>(window) : nullptr;
        info.lpVerb = L"runas";
        info.lpFile = exe.c_str();
        info.lpParameters = L"--restore-point";
        info.nShow = SW_HIDE;
        if (!ShellExecuteExW(&info) || !info.hProcess) {
            finish(GetLastError() == ERROR_CANCELLED ? "cancelled" : "failed");
        } else {
            WaitForSingleObject(info.hProcess, INFINITE);
            DWORD code = kRestorePointFailed;
            GetExitCodeProcess(info.hProcess, &code);
            CloseHandle(info.hProcess);
            finish(code == kRestorePointDone ? "done" : code == kRestorePointOff ? "off" : "failed");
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
