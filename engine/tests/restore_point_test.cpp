#include <windows.h>

#include <doctest/doctest.h>

#include "restore_point_command.h"

using namespace wincust;

TEST_CASE("the restore point runs Windows' own PowerShell, never a file from WinCust's folder") {
    CHECK(restorePointProgram(LR"(C:\Windows\System32)") == LR"(C:\Windows\System32\WindowsPowerShell\v1.0\powershell.exe)");
}

TEST_CASE("the restore point command is fixed and loads no profile or module") {
    const std::wstring args = restorePointArguments();
    CHECK(args.starts_with(L"-NoProfile -NonInteractive -Command "));
    CHECK(args.find(L"CreateRestorePoint('WinCust', 12, 100)") != std::wstring::npos);
    // Cmdlets would auto-load modules from the user's own (writable) module folder into the elevated process.
    for (const wchar_t* cmdlet : {L"Get-", L"Import-", L"Checkpoint-", L"Invoke-"}) {
        CHECK(args.find(cmdlet) == std::wstring::npos);
    }
    CHECK(args.find(L"exit 3") != std::wstring::npos);  // System Restore off or missing
}
