#include "apply.h"

#include <utility>

#include "atomic_file.h"
#include "profiles.h"

namespace wincust {

namespace {

constexpr wchar_t kOriginal[] = L"original.json";
constexpr wchar_t kPending[] = L"pending.json";
constexpr wchar_t kApplied[] = L"applied.json";

enum class LoadState { Missing, Ok, Corrupt };

std::optional<nlohmann::json> parse(const std::string& text) {
    nlohmann::json json = nlohmann::json::parse(text, nullptr, false);
    if (json.is_discarded()) return std::nullopt;
    return json;
}

LoadState loadSnapshot(const std::filesystem::path& path, Snapshot& out) {
    std::error_code ec;
    if (!std::filesystem::exists(path, ec)) return ec ? LoadState::Corrupt : LoadState::Missing;
    const auto text = readFile(path);
    if (!text) return LoadState::Corrupt;
    const auto json = parse(*text);
    if (!json) return LoadState::Corrupt;
    auto snapshot = snapshotFromJson(*json);
    if (!snapshot) return LoadState::Corrupt;
    out = std::move(*snapshot);
    return LoadState::Ok;
}

bool saveSnapshot(const std::filesystem::path& path, const Snapshot& snapshot) {
    return writeFileAtomic(path, toJson(snapshot).dump(2));
}

bool removeFile(const std::filesystem::path& path) {
    return DeleteFileW(path.c_str()) || GetLastError() == ERROR_FILE_NOT_FOUND;  // safety: WinCust's own journal file
}

}  // namespace

ApplyService::ApplyService(RegistryRoot root, std::filesystem::path dir, std::function<void()> notify)
    : root_(std::move(root)), dir_(std::move(dir)), notify_(std::move(notify)) {}

std::filesystem::path ApplyService::file(const wchar_t* name) const {
    return dir_ / name;
}

bool ApplyService::hasPending() const {
    std::error_code ec;
    return std::filesystem::is_regular_file(file(kPending), ec);
}

ApplyService::Result ApplyService::apply(const std::map<std::string, DWORD>& values) {
    if (hasPending()) return {false, "", "pending"};

    // Check everything before touching anything.
    for (const auto& [id, value] : values) {
        const SettingDef* def = findSetting(id);
        if (!def) return {false, id, "unknownSetting"};
        if (!isValid(*def, value)) return {false, id, "badValue"};
    }

    Snapshot targets;
    for (const auto& [id, value] : values) targets[id] = dwordValue(value);
    return applyExact(targets);
}

ApplyService::Result ApplyService::applyExact(const Snapshot& targets) {
    if (hasPending()) return {false, "", "pending"};

    Journal journal;
    for (const auto& [id, value] : targets) {
        const SettingDef* def = findSetting(id);
        if (!def) return {false, id, "unknownSetting"};
        const auto current = root_.read(*def);
        if (!current) return {false, id, "readFailed"};
        journal.oldValues[id] = *current;
        journal.newValues[id] = value;
    }

    Snapshot original;
    if (loadSnapshot(file(kOriginal), original) == LoadState::Corrupt) return {false, "", "storage"};
    for (const auto& [id, value] : journal.oldValues) original.try_emplace(id, value);
    std::error_code ec;
    std::filesystem::create_directories(dir_, ec);
    if (!saveSnapshot(file(kOriginal), original)) return {false, "", "storage"};
    checkpoint("afterOriginal");

    const nlohmann::json json = {{"old", toJson(journal.oldValues)}, {"new", toJson(journal.newValues)}};
    if (!writeFileAtomic(file(kPending), json.dump(2))) return {false, "", "storage"};
    checkpoint("afterJournal");

    bool first = true;
    for (const auto& [id, value] : targets) {
        const SettingDef& def = *findSetting(id);
        const bool written = root_.restore(def, value) && root_.read(def) == value;
        if (!written) {
            if (rollBack(journal)) removeJournal();
            return {false, id, "writeFailed"};
        }
        if (std::exchange(first, false)) checkpoint("afterFirstWrite");
    }
    checkpoint("afterAllWrites");
    notify_();
    return {true, "", ""};
}

bool ApplyService::keep() {
    const auto journal = loadJournal();
    if (!journal) return false;
    checkpoint("beforeKeep");

    Snapshot applied;
    loadSnapshot(file(kApplied), applied);  // if it is unreadable we only lose the "changed outside" hint
    for (const auto& [id, value] : journal->newValues) applied[id] = value;
    if (!saveSnapshot(file(kApplied), applied)) return false;
    checkpoint("afterApplied");
    return removeJournal();
}

bool ApplyService::undo() {
    const auto journal = loadJournal();
    if (!journal) return false;
    return rollBack(*journal) && removeJournal();
}

bool ApplyService::recover() {
    if (!hasPending()) return true;
    const auto journal = loadJournal();
    if (!journal) {
        std::filesystem::path bad = file(kPending);
        bad += L".bad";
        MoveFileExW(file(kPending).c_str(), bad.c_str(), MOVEFILE_REPLACE_EXISTING);  // safety: keeps WinCust's own broken journal as .bad
        return false;
    }
    return rollBack(*journal) && removeJournal();
}

ApplyService::RestoreReport ApplyService::restoreOriginal(bool overwriteOutside) {
    RestoreReport report;
    if (hasPending() && !undo()) {
        report.failed.push_back("pending");
        return report;
    }

    Snapshot original;
    switch (loadSnapshot(file(kOriginal), original)) {
        case LoadState::Missing:
            report.done = true;
            return report;
        case LoadState::Corrupt:
            report.failed.push_back("original");
            return report;
        case LoadState::Ok:
            break;
    }
    Snapshot applied;
    loadSnapshot(file(kApplied), applied);

    bool changed = false;
    for (const auto& [id, value] : original) {
        const SettingDef& def = *findSetting(id);
        const auto current = root_.read(def);
        if (!current) {
            report.failed.push_back(id);
            continue;
        }
        if (*current == value) continue;

        const auto ours = applied.find(id);
        const bool isOurs = ours != applied.end() && ours->second == *current;
        if (!isOurs && !overwriteOutside) {
            report.changedOutside.push_back(id);
            continue;
        }
        if (root_.restore(def, value) && root_.read(def) == value) {
            changed = true;
        } else {
            report.failed.push_back(id);
        }
    }
    if (changed) notify_();

    if (report.changedOutside.empty() && report.failed.empty()) {
        // Drop "applied" first: if we stop in between, the next restore asks instead of guessing.
        report.done = removeFile(file(kApplied)) && removeFile(file(kOriginal));
    }
    return report;
}

std::optional<ApplyService::Journal> ApplyService::loadJournal() const {
    if (!hasPending()) return std::nullopt;
    const auto text = readFile(file(kPending));
    if (!text) return std::nullopt;
    const auto json = parse(*text);
    if (!json || !json->is_object() || !json->contains("old") || !json->contains("new")) return std::nullopt;

    auto oldValues = snapshotFromJson(json->at("old"));
    auto newValues = snapshotFromJson(json->at("new"));
    if (!oldValues || !newValues || oldValues->size() != newValues->size()) return std::nullopt;
    for (const auto& [id, value] : *oldValues) {
        if (!newValues->contains(id)) return std::nullopt;
    }
    return Journal{std::move(*oldValues), std::move(*newValues)};
}

bool ApplyService::rollBack(const Journal& journal) {
    bool ok = true;
    bool changed = false;
    for (const auto& [id, oldValue] : journal.oldValues) {
        const SettingDef& def = *findSetting(id);
        const auto current = root_.read(def);
        if (!current) {
            ok = false;
            continue;
        }
        // Not our value any more: the user changed it meanwhile, so it stays.
        if (*current != journal.newValues.at(id)) continue;
        if (*current == oldValue) continue;
        if (root_.restore(def, oldValue) && root_.read(def) == oldValue) {
            changed = true;
        } else {
            ok = false;
        }
    }
    if (changed) notify_();
    return ok;
}

bool ApplyService::removeJournal() const {
    return removeFile(file(kPending));
}

}  // namespace wincust
