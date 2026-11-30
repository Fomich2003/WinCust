#pragma once
#include <filesystem>
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <vector>

#include "registry.h"
#include "snapshot.h"

namespace wincust {

// The only place that changes Windows settings. Every change can be undone, also after a crash.
//
// Files in `dir`:
//   original.json  value of each setting before WinCust touched it the first time; entries are never overwritten
//   pending.json   journal of an Apply the user has not confirmed yet (old and new values)
//   applied.json   values the user confirmed, used to notice changes made outside WinCust
class ApplyService {
public:
    struct Result {
        bool ok = false;
        std::string failedId;  // setting that failed, if any
        std::string error;     // "unknownSetting", "badValue", "pending", "readFailed", "storage", "writeFailed"
    };
    struct RestoreReport {
        bool done = false;
        std::vector<std::string> changedOutside;  // left alone unless overwriteOutside
        std::vector<std::string> failed;
    };

    ApplyService(RegistryRoot root, std::filesystem::path dir, std::function<void()> notify);
    virtual ~ApplyService() = default;

    Result apply(const std::map<std::string, DWORD>& values);
    // The same for exact values, which may also be "absent". Ids must be allowlisted.
    Result applyExact(const Snapshot& targets);
    bool hasPending() const;
    bool keep();
    bool undo();     // false when nothing is pending or a value could not be restored
    bool recover();  // call at start; false when a pending Apply could not be fully rolled back
    RestoreReport restoreOriginal(bool overwriteOutside);

protected:
    // Test seam: lets the crash test stop the process at a named point. Does nothing here.
    virtual void checkpoint(const char* /*name*/) {}

private:
    struct Journal {
        Snapshot oldValues;
        Snapshot newValues;
    };

    std::filesystem::path file(const wchar_t* name) const;
    std::optional<Journal> loadJournal() const;
    bool rollBack(const Journal& journal);
    bool removeJournal() const;

    RegistryRoot root_;
    std::filesystem::path dir_;
    std::function<void()> notify_;
};

}  // namespace wincust
