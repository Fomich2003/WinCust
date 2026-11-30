#pragma once
#include <map>
#include <nlohmann/json.hpp>
#include <optional>
#include <string>

#include "registry.h"

namespace wincust {

using Snapshot = std::map<std::string, RegValue>;  // setting id -> value

nlohmann::json toJson(const Snapshot& snapshot);
// nullopt when the JSON is malformed or names a setting that is not allowlisted.
std::optional<Snapshot> snapshotFromJson(const nlohmann::json& json);

}  // namespace wincust
