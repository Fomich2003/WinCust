#pragma once
#include <filesystem>
#include <map>
#include <string>
#include <vector>

#include "registry.h"
#include "snapshot.h"

namespace wincust {

inline constexpr char kStandardProfile[] = "standard";

struct Profile {
    std::string id;
    std::map<std::string, DWORD> values;  // everything else stays as it was before the first profile
};

// "games" and "work". "standard" is not a profile of its own: it returns what the others changed.
const std::vector<Profile>& profileDefs();
const Profile* findProfile(std::string_view id);

// Which profile is on and what the PC had before the first one.
struct ProfileState {
    std::string active = kStandardProfile;
    Snapshot base;

    // Missing or broken file: standard, nothing to return. A broken one is kept as "<name>.bad".
    static ProfileState load(const std::filesystem::path& path);
    bool save(const std::filesystem::path& path) const;
};

struct ProfilePlan {
    Snapshot targets;   // only values that really have to change
    ProfileState next;  // to be saved when the user keeps the change
};

// What switching to `id` means right now. Values the user changed while a profile was on are left alone.
// nullopt for an unknown profile or when a value cannot be read.
std::optional<ProfilePlan> planProfile(const std::string& id, const ProfileState& state, const RegistryRoot& root);

RegValue dwordValue(DWORD value);

}  // namespace wincust
