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

void readPlace(const json& root, const char* key, WidgetPlace& out) {
    const json* object = child(root, key);
    if (!object) return;
    readBool(*object, "enabled", out.enabled);
    readInt(*object, "x", out.x, kMinPos, kMaxPos);
    readInt(*object, "y", out.y, kMinPos, kMaxPos);
}

json placeJson(const WidgetPlace& place) {
    return {{"enabled", place.enabled}, {"x", place.x}, {"y", place.y}};
}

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
    readPlace(root, "system", c.system);
    readPlace(root, "network", c.network);
    readPlace(root, "disk", c.disk);
    readPlace(root, "battery", c.battery);
    readPlace(root, "music", c.music);
    return c;
}

WidgetPlace Config::place(WidgetId id) const {
    switch (id) {
        case WidgetId::Clock:
            return {clock.enabled, clock.x, clock.y};
        case WidgetId::System:
            return system;
        case WidgetId::Network:
            return network;
        case WidgetId::Disk:
            return disk;
        case WidgetId::Battery:
            return battery;
        case WidgetId::Music:
            return music;
    }
    return {};
}

void Config::move(WidgetId id, int x, int y) {
    const auto set = [&](auto& widget) {
        widget.x = x;
        widget.y = y;
    };
    switch (id) {
        case WidgetId::Clock:
            return set(clock);
        case WidgetId::System:
            return set(system);
        case WidgetId::Network:
            return set(network);
        case WidgetId::Disk:
            return set(disk);
        case WidgetId::Battery:
            return set(battery);
        case WidgetId::Music:
            return set(music);
    }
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
        {"system", placeJson(system)},
        {"network", placeJson(network)},
        {"disk", placeJson(disk)},
        {"battery", placeJson(battery)},
        {"music", placeJson(music)},
    };
}

bool Config::save(const std::filesystem::path& path) const {
    std::error_code ec;
    std::filesystem::create_directories(path.parent_path(), ec);
    return writeFileAtomic(path, toJson().dump(2));
}

}  // namespace wincust
