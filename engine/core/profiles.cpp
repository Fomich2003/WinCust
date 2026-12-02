#include "profiles.h"

#include <algorithm>
#include <nlohmann/json.hpp>
#include <set>

#include "atomic_file.h"

namespace wincust {

RegValue dwordValue(DWORD value) {
    const BYTE* bytes = reinterpret_cast<const BYTE*>(&value);
    return RegValue{true, REG_DWORD, std::vector<BYTE>(bytes, bytes + sizeof(value))};
}

const std::vector<Profile>& profileDefs() {
    static const std::vector<Profile> defs = {
        {"games",
         {{"power.acMode", 1}, {"game.mode", 1}, {"anim.client", 0}, {"anim.minimize", 0}, {"anim.menu", 0}}},
        {"work", {{"power.acMode", 0}}},
    };
    return defs;
}

const Profile* findProfile(std::string_view id) {
    for (const Profile& p : profileDefs()) {
        if (p.id == id) return &p;
    }
    return nullptr;
}

ProfileState ProfileState::load(const std::filesystem::path& path) {
    ProfileState state;
    const auto text = readFile(path);
    if (!text) return state;
    const auto json = nlohmann::json::parse(*text, nullptr, false);
    if (json.is_object() && json.contains("active") && json.contains("base") && json.at("active").is_string()) {
        const auto active = json.at("active").get<std::string>();
        auto base = snapshotFromJson(json.at("base"));
        if (base && findProfile(active)) {
            state.active = active;
            state.base = std::move(*base);
            return state;
        }
        if (base && active == kStandardProfile) return state;
    }
    std::filesystem::path bad = path;
    bad += L".bad";
    MoveFileExW(path.c_str(), bad.c_str(), MOVEFILE_REPLACE_EXISTING);  // safety: keeps WinCust's own broken profile file as .bad
    return state;
}

bool ProfileState::save(const std::filesystem::path& path) const {
    std::error_code ec;
    std::filesystem::create_directories(path.parent_path(), ec);
    return writeFileAtomic(path, nlohmann::json{{"active", active}, {"base", toJson(base)}}.dump(2));
}

std::optional<ProfilePlan> planProfile(const std::string& id, const ProfileState& state, const RegistryRoot& root) {
    const Profile* wanted = findProfile(id);
    if (!wanted && id != kStandardProfile) return std::nullopt;

    ProfilePlan plan;
    plan.next.active = id;

    Snapshot base = state.base;
    if (state.active == kStandardProfile) {
        base.clear();
        for (const Profile& profile : profileDefs()) {
            for (const auto& [setting, value] : profile.values) {
                if (base.contains(setting)) continue;
                // A setting this PC does not have is left out of every profile.
                if (const auto current = root.read(*findSetting(setting))) base[setting] = *current;
            }
        }
    }

    const Profile* active = findProfile(state.active);
    for (const auto& [setting, before] : base) {
        const auto current = root.read(*findSetting(setting));
        if (!current) return std::nullopt;

        RegValue target = before;
        if (wanted) {
            const auto value = wanted->values.find(setting);
            if (value != wanted->values.end()) target = dwordValue(value->second);
        }
        if (active) {
            const auto ours = active->values.find(setting);
            const RegValue expected = ours != active->values.end() ? dwordValue(ours->second) : before;
            // The user changed it meanwhile. Going back to standard must not take that away.
            if (*current != expected && !wanted) continue;
        }
        if (*current != target) plan.targets[setting] = target;
    }
    if (wanted) plan.next.base = std::move(base);
    return plan;
}

}  // namespace wincust
