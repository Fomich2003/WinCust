#include "music.h"

#include <windows.h>

#include <algorithm>
#include <future>

#include "metrics.h"
#include "text.h"

namespace wincust {

namespace {

using nlohmann::json;

constexpr size_t kMaxText = 120;

std::string cleanText(const json& value) {
    if (!value.is_string()) return {};
    std::string text = value.get<std::string>();
    std::erase_if(text, [](char c) { return static_cast<unsigned char>(c) < 0x20; });
    return toUtf8(shorten(toWide(text), kMaxText));
}

std::wstring encode(const std::string& text) {
    static constexpr char hex[] = "0123456789ABCDEF";
    std::wstring out;
    for (const unsigned char c : text) {
        if (isalnum(c) || c == '-' || c == '_' || c == '.' || c == '~') {
            out += static_cast<wchar_t>(c);
        } else {
            out += L'%';
            out += static_cast<wchar_t>(hex[c >> 4]);
            out += static_cast<wchar_t>(hex[c & 15]);
        }
    }
    return out;
}

json fail(const char* error) {
    return {{"ok", false}, {"error", error}};
}

std::optional<size_t> indexOf(const json& message, size_t size) {
    const auto it = message.find("index");
    if (it == message.end() || !it->is_number_integer()) return std::nullopt;
    const int64_t index = it->get<int64_t>();
    if (index < 0 || static_cast<size_t>(index) >= size) return std::nullopt;
    return static_cast<size_t>(index);
}

}  // namespace

const std::vector<std::string>& musicCountries() {
    static const std::vector<std::string> countries = {"ua", "us", "gb", "pl", "de", "fr", "es", "it", "ca", "au",
                                                       "br", "mx", "jp", "kr", "in", "tr", "nl", "se", "cz", "ro"};
    return countries;
}

std::optional<std::vector<Song>> parseAppleChart(std::string_view text) {
    const json root = json::parse(text, nullptr, false);
    if (!root.is_object() || !root.contains("feed") || !root.at("feed").is_object()) return std::nullopt;
    const auto results = root.at("feed").find("results");
    if (results == root.at("feed").end() || !results->is_array()) return std::nullopt;
    std::vector<Song> songs;
    for (const json& item : *results) {
        if (songs.size() == 10) break;
        if (!item.is_object()) continue;
        Song song{cleanText(item.value("artistName", json())), cleanText(item.value("name", json()))};
        if (!song.artist.empty() && !song.title.empty()) songs.push_back(std::move(song));
    }
    return songs;
}

std::optional<std::vector<Station>> parseStations(std::string_view text) {
    const json root = json::parse(text, nullptr, false);
    if (!root.is_array()) return std::nullopt;
    std::vector<Station> stations;
    for (const json& item : root) {
        if (stations.size() == 2) break;
        if (!item.is_object()) continue;
        Station station{cleanText(item.value("name", json())), cleanText(item.value("homepage", json()))};
        const bool web = station.homepage.starts_with("https://") || station.homepage.starts_with("http://");
        if (!station.name.empty() && web) stations.push_back(std::move(station));
    }
    return stations;
}

std::wstring youtubeSearchUrl(const Song& song) {
    return L"https://www.youtube.com/results?search_query=" + encode(song.artist + " " + song.title);
}

std::wstring spotifySearchUri(const Song& song) {
    return L"spotify:search:" + encode(song.artist + " " + song.title);
}

MusicService::MusicService(Hooks hooks) : hooks_(std::move(hooks)) {}

std::optional<json> MusicService::handle(const json& message) {
    const std::string cmd = message.value("cmd", std::string());
    if (cmd != "music" && cmd != "openSong" && cmd != "openStation") return std::nullopt;

    json reply;
    if (cmd == "music") {
        reply = load(message);
    } else {
        std::wstring target;
        {
            std::lock_guard lock(mutex_);
            if (cmd == "openSong") {
                if (const auto index = indexOf(message, songs_.size())) {
                    target = hooks_.spotifyInstalled() ? spotifySearchUri(songs_[*index]) : youtubeSearchUrl(songs_[*index]);
                }
            } else if (const auto index = indexOf(message, stations_.size())) {
                target = toWide(stations_[*index].homepage);
            }
        }
        reply = target.empty() ? fail("badMessage") : hooks_.open(target) ? json{{"ok", true}} : fail("openFailed");
    }
    if (message.contains("id")) reply["id"] = message.at("id");
    return reply;
}

json MusicService::load(const json& message) {
    if (!hooks_.allowed()) return fail("notAllowed");
    const auto country = message.find("country");
    if (country == message.end() || !country->is_string()) return fail("badMessage");
    const std::string code = country->get<std::string>();
    const auto& known = musicCountries();
    if (std::find(known.begin(), known.end(), code) == known.end()) return fail("badMessage");

    std::wstring upper = toWide(code);
    CharUpperBuffW(upper.data(), static_cast<DWORD>(upper.size()));
    // Both downloads at once: the window waits for this reply before its next message.
    auto chartTask = std::async(std::launch::async, hooks_.fetch, std::wstring(L"rss.marketingtools.apple.com"),
                                L"/api/v2/" + toWide(code) + L"/music/most-played/10/songs.json");
    const auto radio = hooks_.fetch(L"all.api.radio-browser.info",
                                    L"/json/stations/bycountrycodeexact/" + upper +
                                        L"?order=votes&reverse=true&limit=10&hidebroken=true");
    const auto chart = chartTask.get();
    const auto songs = chart ? parseAppleChart(*chart) : std::nullopt;
    const auto stations = radio ? parseStations(*radio) : std::nullopt;
    if (!songs && !stations) return fail("offline");

    std::lock_guard lock(mutex_);
    songs_ = songs.value_or(std::vector<Song>{});
    stations_ = stations.value_or(std::vector<Station>{});
    json songList = json::array();
    for (const Song& s : songs_) songList.push_back({{"artist", s.artist}, {"title", s.title}});
    json stationList = json::array();
    for (const Station& s : stations_) stationList.push_back({{"name", s.name}});
    return {{"ok", true},
            {"country", code},
            {"songs", songList},
            {"stations", stationList},
            {"chartMissing", !songs.has_value()},
            {"spotify", hooks_.spotifyInstalled()}};
}

}  // namespace wincust
