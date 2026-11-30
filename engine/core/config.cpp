#include "config.h"

#include <windows.h>

#include <algorithm>
#include <nlohmann/json.hpp>

#include "atomic_file.h"

namespace wincust {

namespace {

using nlohmann::json;

void readBool(const json& object, const char* key, bool& out) {
    const auto it = object.find(key);
    if (it != object.end() && it->is_boolean()) out = it->get<bool>();
}

void readInt(const json& object, const char* key, int& out, int min, int max) {
    const auto it = object.find(key);
    if (it == object.end() || !it->is_number_integer()) return;
    const auto value = it->get<int64_t>();
    out = static_cast<int>(std::clamp<int64_t>(value, min, max));
}

const json* child(const json& object, const char* key) {
    const auto it = object.find(key);
    return it != object.end() && it->is_object() ? &*it : nullptr;
}

constexpr int kMinPos = -32768;
constexpr int kMaxPos = 32767;

}  // namespace

Config Config::load(const std::filesystem::path& path) {
    Config c;
    const auto text = readFile(path);
    if (!text) return c;

    const json root = json::parse(*text, nullptr, false);
    if (root.is_discarded() || !root.is_object()) {
        std::filesystem::path bad = path;
        bad += L".bad";
        MoveFileExW(path.c_str(), bad.c_str(), MOVEFILE_REPLACE_EXISTING);
        return c;
    }
    return fromJson(root);
}

Config Config::fromJson(const json& root) {
    Config c;
    if (!root.is_object()) return c;

    const auto language = root.find("language");
    if (language != root.end() && language->is_string()) {
        const auto value = language->get<std::string>();
        if (value == "uk" || value == "en") c.language = value;
    }
    readBool(root, "wizardDone", c.wizardDone);
    if (const json* clock = child(root, "clock")) {
        readBool(*clock, "enabled", c.clock.enabled);
        readInt(*clock, "x", c.clock.x, kMinPos, kMaxPos);
        readInt(*clock, "y", c.clock.y, kMinPos, kMaxPos);
        readInt(*clock, "size", c.clock.size, 28, 96);
        readBool(*clock, "showDate", c.clock.showDate);
        readBool(*clock, "showSeconds", c.clock.showSeconds);
    }
    if (const json* system = child(root, "system")) {
        readBool(*system, "enabled", c.system.enabled);
        readInt(*system, "x", c.system.x, kMinPos, kMaxPos);
        readInt(*system, "y", c.system.y, kMinPos, kMaxPos);
    }
    return c;
}

json Config::toJson() const {
    return {
        {"language", language},
        {"wizardDone", wizardDone},
        {"clock",
         {{"enabled", clock.enabled},
          {"x", clock.x},
          {"y", clock.y},
          {"size", clock.size},
          {"showDate", clock.showDate},
          {"showSeconds", clock.showSeconds}}},
        {"system", {{"enabled", system.enabled}, {"x", system.x}, {"y", system.y}}},
    };
}

bool Config::save(const std::filesystem::path& path) const {
    std::error_code ec;
    std::filesystem::create_directories(path.parent_path(), ec);
    return writeFileAtomic(path, toJson().dump(2));
}

}  // namespace wincust
