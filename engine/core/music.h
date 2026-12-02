#pragma once
#include <functional>
#include <mutex>
#include <nlohmann/json.hpp>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace wincust {

struct Song {
    std::string artist;
    std::string title;
    bool operator==(const Song&) const = default;
};

struct Station {
    std::string name;
    std::string homepage;  // http or https only
    bool operator==(const Station&) const = default;
};

// Countries the Music tab offers: two-letter codes, lower case.
const std::vector<std::string>& musicCountries();

// Apple's public "most played" feed. Keeps at most 10 songs; nullopt when the text is not that feed.
std::optional<std::vector<Song>> parseAppleChart(std::string_view json);
// radio-browser.info station list. Keeps at most 2 stations with a web page; nullopt when the text is not a list.
std::optional<std::vector<Station>> parseStations(std::string_view json);

std::wstring youtubeSearchUrl(const Song& song);
std::wstring spotifySearchUri(const Song& song);

// The Music tab: the only part of WinCust that goes online, and only after the user allowed it.
// It never takes a link from the window: songs and stations are opened by their number in the last list.
class MusicService {
public:
    struct Hooks {
        // Downloads https://<host><path>; nullopt on any error.
        std::function<std::optional<std::string>(const std::wstring& host, const std::wstring& path)> fetch;
        std::function<bool()> allowed;           // the user turned online music on
        std::function<bool()> spotifyInstalled;
        std::function<bool(const std::wstring& target)> open;  // a URL or spotify: link, for the shell
    };

    explicit MusicService(Hooks hooks);

    // A reply for music commands; nullopt for every other command, which the engine handles.
    std::optional<nlohmann::json> handle(const nlohmann::json& message);

private:
    nlohmann::json load(const nlohmann::json& message);

    Hooks hooks_;
    std::mutex mutex_;  // guards the lists; downloads run without it
    std::vector<Song> songs_;
    std::vector<Station> stations_;
};

}  // namespace wincust
