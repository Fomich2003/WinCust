#pragma once
#include <string>

namespace wincust {

// The restore point is made by Windows' own PowerShell, started elevated with a fixed command. WinCust's own exe
// is never elevated: it lives in a folder the user (and anything running as the user) can write to.
std::wstring restorePointProgram(const std::wstring& systemDir);

// Exit codes: 0 created (or Windows kept today's one), 3 System Restore off or missing on this Windows, 1 failed.
std::wstring restorePointArguments();

}  // namespace wincust
