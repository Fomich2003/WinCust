#include "autostart.h"

#include <windows.h>

#include <string>

namespace wincust {

namespace {

constexpr wchar_t kRun[] = LR"(Software\Microsoft\Windows\CurrentVersion\Run)";
constexpr wchar_t kName[] = L"WinCust";

std::wstring command() {
    std::wstring path(32768, L'\0');
    const DWORD length = GetModuleFileNameW(nullptr, path.data(), static_cast<DWORD>(path.size()));
    if (length == 0 || length >= path.size()) return {};
    path.resize(length);
    return L"\"" + path + L"\"";
}

}  // namespace

bool autostartEnabled() {
    return RegGetValueW(HKEY_CURRENT_USER, kRun, kName, RRF_RT_REG_SZ, nullptr, nullptr, nullptr) == ERROR_SUCCESS;
}

bool setAutostart(bool enabled) {
    if (!enabled) {
        const LSTATUS status = RegDeleteKeyValueW(HKEY_CURRENT_USER, kRun, kName);  // safety: removes only WinCust's own Run value in HKCU
        return status == ERROR_SUCCESS || status == ERROR_FILE_NOT_FOUND;
    }
    const std::wstring value = command();
    return !value.empty() &&
           RegSetKeyValueW(HKEY_CURRENT_USER, kRun, kName, REG_SZ, value.c_str(),  // safety: writes only WinCust's own Run value in HKCU
                           static_cast<DWORD>((value.size() + 1) * sizeof(wchar_t))) == ERROR_SUCCESS;
}

}  // namespace wincust
