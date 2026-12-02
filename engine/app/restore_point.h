#pragma once
#include <cstdint>
#include <mutex>
#include <string>

namespace wincust {

// Exit codes of "WinCustEngine.exe --restore-point".
inline constexpr int kRestorePointDone = 0;
inline constexpr int kRestorePointFailed = 1;
inline constexpr int kRestorePointOff = 3;  // System Protection is off, or this Windows has no System Restore

// Runs in the elevated copy: asks Windows for a restore point and returns one of the codes above.
int createRestorePoint();

// Starts the elevated copy (UAC) and remembers how it ended. The state is kept in memory only.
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
