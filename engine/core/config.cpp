#include "config.h"

#include <windows.h>

#include <algorithm>
#include <nlohmann/json.hpp>

#include "atomic_file.h"
#include "metrics.h"
#include "music.h"
#include "settings.h"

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

// Removes control characters (keeps line breaks if allowed) and cuts to a number of letters, never inside one.
std::string cleanText(const std::string& text, size_t maxLetters, bool lines) {
    std::string out;
    size_t letters = 0;
    for (size_t i = 0; i < text.size();) {
        const unsigned char c = static_cast<unsigned char>(text[i]);
        const size_t length = c < 0x80 ? 1 : (c >> 5) == 0x6 ? 2 : (c >> 4) == 0xE ? 3 : (c >> 3) == 0x1E ? 4 : 1;
        if (c < 0x20 && !(lines && c == '\n')) {
            ++i;
            continue;
        }
        if (letters == maxLetters) break;
        out.append(text, i, length);
        ++letters;
        i += length;
    }
    return out;
}

void readText(const json& root, const char* key, std::string& out, size_t maxLetters, bool lines) {
    const auto it = root.find(key);
    if (it != root.end() && it->is_string()) out = cleanText(it->get<std::string>(), maxLetters, lines);
}

void readStyle(const json& root, WidgetStyle& style) {
    const json* object = child(root, "style");
    if (!object) return;
    const auto color = object->find("color");
    if (color != object->end() && color->is_string()) {
        std::string value = color->get<std::string>();
        const bool hex = value.size() == 7 && value[0] == '#' &&
                         std::all_of(value.begin() + 1, value.end(), [](char c) { return isxdigit(static_cast<unsigned char>(c)); });
        if (hex) {
            std::transform(value.begin(), value.end(), value.begin(), [](char c) { return static_cast<char>(toupper(c)); });
            style.color = value;
        }
    }
    readInt(*object, "background", style.background, 0, 2);
    readInt(*object, "opacity", style.opacity, 0, 100);
    readInt(*object, "font", style.font, 0, 3);
    readInt(*object, "scale", style.scale, 70, 160);
}

void readSkins(const json& root, WidgetSkins& skins) {
    const json* object = child(root, "skins");
    if (!object) return;
    readInt(*object, "clock", skins.clock, 0, SkinCount::clock - 1);
    readInt(*object, "system", skins.system, 0, SkinCount::system - 1);
    readInt(*object, "network", skins.network, 0, SkinCount::network - 1);
    readInt(*object, "disk", skins.disk, 0, SkinCount::disk - 1);
    readInt(*object, "battery", skins.battery, 0, SkinCount::battery - 1);
    readInt(*object, "music", skins.music, 0, SkinCount::music - 1);
    readInt(*object, "countdown", skins.countdown, 0, SkinCount::countdown - 1);
    readInt(*object, "calendar", skins.calendar, 0, SkinCount::calendar - 1);
}

void readLooks(const json& root, std::vector<SavedLook>& looks) {
    const auto list = root.find("myLooks");
    if (list == root.end() || !list->is_array()) return;
    for (const json& item : *list) {
        if (looks.size() == kMaxSavedLooks) break;
        if (!item.is_object()) continue;
        SavedLook look;
        readText(item, "name", look.name, 40, false);
        const auto first = look.name.find_first_not_of(' ');
        if (first == std::string::npos) continue;
        look.name = look.name.substr(first, look.name.find_last_not_of(' ') - first + 1);
        if (const json* settings = child(item, "settings")) {
            for (const auto& [id, value] : settings->items()) {
                const SettingDef* def = findSetting(id);
                if (!def || !value.is_number_integer()) continue;
                const int64_t raw = value.get<int64_t>();
                if (raw < 0 || raw > 0xFFFFFFFFll) continue;
                const auto number = static_cast<DWORD>(raw);
                if (isValid(*def, number)) look.settings[id] = number;
            }
        }
        // Read through a Config, so only known widget keys with sane values are kept.
        if (const json* widgets = child(item, "widgets")) {
            json clean = *widgets;
            clean.erase("myLooks");
            look.widgets = Config::fromJson(clean).widgetsJson();
        } else {
            look.widgets = Config{}.widgetsJson();
        }
        looks.push_back(std::move(look));
    }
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
        MoveFileExW(path.c_str(), bad.c_str(), MOVEFILE_REPLACE_EXISTING);  // safety: keeps WinCust's own broken config as .bad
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
        for (const char* known : kLanguages) {
            if (value == known) c.language = value;
        }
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
    readPlace(root, "notes", c.notes);
    readPlace(root, "countdown", c.countdown);
    readPlace(root, "calendar", c.calendar);
    readStyle(root, c.style);
    readSkins(root, c.skins);
    readText(root, "notesText", c.notesText, 300, true);
    readText(root, "countdownTitle", c.countdownTitle, 40, false);
    readText(root, "countdownDate", c.countdownDate, 10, false);
    if (!parseDate(c.countdownDate)) c.countdownDate.clear();
    readLooks(root, c.myLooks);
    readBool(root, "musicOnline", c.musicOnline);
    readBool(root, "restoreOffered", c.restoreOffered);
    const auto country = root.find("musicCountry");
    if (country != root.end() && country->is_string()) {
        const auto& known = musicCountries();
        if (std::find(known.begin(), known.end(), country->get<std::string>()) != known.end()) {
            c.musicCountry = country->get<std::string>();
        }
    }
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
        case WidgetId::Notes:
            return notes;
        case WidgetId::Countdown:
            return countdown;
        case WidgetId::Calendar:
            return calendar;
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
        case WidgetId::Notes:
            return set(notes);
        case WidgetId::Countdown:
            return set(countdown);
        case WidgetId::Calendar:
            return set(calendar);
    }
}

json Config::toJson() const {
    json root = widgetsJson();
    root["language"] = language;
    root["wizardDone"] = wizardDone;
    json looks = json::array();
    for (const SavedLook& look : myLooks) {
        looks.push_back({{"name", look.name}, {"settings", look.settings}, {"widgets", look.widgets}});
    }
    root["myLooks"] = std::move(looks);
    root["musicOnline"] = musicOnline;
    root["musicCountry"] = musicCountry;
    root["restoreOffered"] = restoreOffered;
    return root;
}

json Config::widgetsJson() const {
    return {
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
        {"notes", placeJson(notes)},
        {"countdown", placeJson(countdown)},
        {"calendar", placeJson(calendar)},
        {"style",
         {{"color", style.color},
          {"background", style.background},
          {"opacity", style.opacity},
          {"font", style.font},
          {"scale", style.scale}}},
        {"skins",
         {{"clock", skins.clock},
          {"system", skins.system},
          {"network", skins.network},
          {"disk", skins.disk},
          {"battery", skins.battery},
          {"music", skins.music},
          {"countdown", skins.countdown},
          {"calendar", skins.calendar}}},
        {"notesText", notesText},
        {"countdownTitle", countdownTitle},
        {"countdownDate", countdownDate},
    };
}

bool Config::save(const std::filesystem::path& path) const {
    std::error_code ec;
    std::filesystem::create_directories(path.parent_path(), ec);
    return writeFileAtomic(path, toJson().dump(2));
}

}  // namespace wincust
