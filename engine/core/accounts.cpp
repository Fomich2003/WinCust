#include "accounts.h"

#include <windows.h>
#include <lm.h>

#include "text.h"

namespace wincust {

std::vector<Account> listAccounts() {
    wchar_t current[UNLEN + 1] = {};
    DWORD length = ARRAYSIZE(current);
    if (!GetUserNameW(current, &length)) current[0] = L'\0';

    std::vector<Account> accounts = {{toUtf8(current), true}};
    LPBYTE buffer = nullptr;
    DWORD read = 0;
    DWORD total = 0;
    const NET_API_STATUS status =
        NetUserEnum(nullptr, 1, FILTER_NORMAL_ACCOUNT, &buffer, MAX_PREFERRED_LENGTH, &read, &total, nullptr);
    if (status == NERR_Success || status == ERROR_MORE_DATA) {
        const auto* users = reinterpret_cast<const USER_INFO_1*>(buffer);
        for (DWORD i = 0; i < read; ++i) {
            if (users[i].usri1_flags & UF_ACCOUNTDISABLE) continue;
            if (_wcsicmp(users[i].usri1_name, current) == 0) continue;
            accounts.push_back({toUtf8(users[i].usri1_name), false});
        }
    }
    if (buffer) NetApiBufferFree(buffer);
    return accounts;
}

}  // namespace wincust
