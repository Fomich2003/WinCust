#include "restore_point_command.h"

namespace wincust {

std::wstring restorePointProgram(const std::wstring& systemDir) {
    return systemDir + LR"(\WindowsPowerShell\v1.0\powershell.exe)";
}

std::wstring restorePointArguments() {
    // Only the [wmiclass] accelerator and plain language: no cmdlet, so no module is loaded into the elevated
    // process. 12 = MODIFY_SETTINGS, 100 = BEGIN_SYSTEM_CHANGE; 1058 = the System Restore service is disabled.
    return LR"(-NoProfile -NonInteractive -Command "try { $c = [wmiclass]'\\.\root\default:SystemRestore' } catch { exit 3 }; )"
           LR"(if ($null -eq $c) { exit 3 }; $r = $c.CreateRestorePoint('WinCust', 12, 100).ReturnValue; )"
           LR"(if ($r -eq 0) { exit 0 } elseif ($r -eq 1058) { exit 3 } else { exit 1 }")";
}

}  // namespace wincust
