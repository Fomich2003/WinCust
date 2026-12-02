#pragma once
#include <cstdint>
#include <mutex>
#include <string>

namespace wincust {

// Runs the restore point command without asking for elevation and waits. Used by the CI check, where the runner
// is already admin: returns the command's exit code (0 done, 3 off or missing, 1 failed).
int runRestorePointNow();

// Starts Windows' PowerShell elevated (UAC) with the fixed restore point command and remembers how it ended.
// The state is kept in memory only.
class RestorePointRunner {
public:
    // window: the WinCust window that owns the UAC prompt, or 0.
    bool start(uint64_t window);
    // idle, waiting, done, off, failed or cancelled.
    std::string state() const;

private:
    void finish(const char* state);

    mutable std::mutex mutex_;
    std::string state_ = "idle";
};

}  // namespace wincust
