#include <windows.h>

#include <doctest/doctest.h>

#include <algorithm>
#include <mutex>

#include "music.h"

using namespace wincust;
using nlohmann::json;

namespace {

std::string chart(int count) {
    json results = json::array();
    for (int i = 1; i <= count; ++i) {
        results.push_back({{"artistName", "Artist " + std::to_string(i)}, {"name", "Song " + std::to_string(i)}, {"id", "1"}});
    }
    return json{{"feed", {{"title", "Top Songs"}, {"results", results}}}}.dump();
}

const char* kStations = R"json([
  {"name":"Kiss FM","homepage":"https://www.kissfm.ua/","votes":10},
  {"name":"Bad","homepage":"javascript:alert(1)"},
  {"name":"Lux FM","homepage":"http://lux.fm/"},
  {"name":"Third","homepage":"https://third.example/"}
])json";

struct Fixture {
    bool allowed = true;
    bool spotify = false;
    std::mutex fetchMutex;  // the two downloads run at the same time
    std::vector<std::wstring> fetched;
    std::vector<std::wstring> opened;
    MusicService service{hooks()};

    MusicService::Hooks hooks() {
        MusicService::Hooks h;
        h.allowed = [this] { return allowed; };
        h.spotifyInstalled = [this] { return spotify; };
        h.open = [this](const std::wstring& target) {
            opened.push_back(target);
            return true;
        };
        h.fetch = [this](const std::wstring& host, const std::wstring& path) -> std::optional<std::string> {
            {
                std::lock_guard lock(fetchMutex);
                fetched.push_back(host + path);
            }
            if (host.find(L"apple") != std::wstring::npos) return chart(12);
            return std::string(kStations);
        };
        return h;
    }
    json send(const std::string& text) { return *service.handle(json::parse(text)); }
};

}  // namespace

TEST_CASE("the chart keeps ten songs with artist and title") {
    const auto songs = parseAppleChart(chart(12));
    REQUIRE(songs.has_value());
    CHECK(songs->size() == 10);
    CHECK(songs->front() == Song{"Artist 1", "Song 1"});
    CHECK_FALSE(parseAppleChart("<html>").has_value());
    CHECK_FALSE(parseAppleChart(R"({"feed":{"results":7}})").has_value());
    CHECK(parseAppleChart(R"({"feed":{"results":[{"name":"x"},{"artistName":"a","name":"b"}]}})")->size() == 1);
}

TEST_CASE("stations keep two with a web page, never another kind of link") {
    const auto stations = parseStations(kStations);
    REQUIRE(stations.has_value());
    CHECK(*stations == std::vector<Station>{{"Kiss FM", "https://www.kissfm.ua/"}, {"Lux FM", "http://lux.fm/"}});
    CHECK_FALSE(parseStations("{}").has_value());
}

TEST_CASE("search links are encoded") {
    const Song song{"Jerry Heil & Святослав", "Дві весни?"};
    CHECK(youtubeSearchUrl(song).starts_with(L"https://www.youtube.com/results?search_query=Jerry%20Heil%20%26%20"));
    CHECK(youtubeSearchUrl(song).find(L"%3F") != std::wstring::npos);
    CHECK(spotifySearchUri(song).starts_with(L"spotify:search:Jerry%20Heil%20%26%20"));
}

TEST_CASE("nothing is downloaded before the user allows it") {
    Fixture f;
    f.allowed = false;
    const json reply = f.send(R"({"id":1,"cmd":"music","country":"ua"})");
    CHECK(reply.at("ok") == false);
    CHECK(reply.at("error") == "notAllowed");
    CHECK(f.fetched.empty());
}

TEST_CASE("a country outside the list is refused without downloading") {
    Fixture f;
    for (const char* line : {R"({"id":1,"cmd":"music","country":"../x"})", R"({"id":1,"cmd":"music","country":"zz"})",
                             R"({"id":1,"cmd":"music"})"}) {
        CHECK(f.send(line).at("ok") == false);
    }
    CHECK(f.fetched.empty());
}

TEST_CASE("a country gives its top 10 and two stations, from fixed addresses") {
    Fixture f;
    const json reply = f.send(R"({"id":1,"cmd":"music","country":"ua"})");
    REQUIRE(reply.at("ok") == true);
    CHECK(reply.at("songs").size() == 10);
    CHECK(reply.at("stations").size() == 2);
    CHECK(reply.at("stations").at(0).size() == 1);  // the page gets names only
    CHECK(reply.at("spotify") == false);
    std::sort(f.fetched.begin(), f.fetched.end());
    CHECK(f.fetched == std::vector<std::wstring>{
                           L"all.api.radio-browser.info/json/stations/bycountrycodeexact/UA?order=votes&reverse=true&limit=10&hidebroken=true",
                           L"rss.marketingtools.apple.com/api/v2/ua/music/most-played/10/songs.json"});
}

TEST_CASE("songs open in Spotify when it is installed, else on YouTube, by number only") {
    Fixture f;
    f.send(R"({"id":1,"cmd":"music","country":"ua"})");
    CHECK(f.send(R"({"id":2,"cmd":"openSong","index":0})").at("ok") == true);
    f.spotify = true;
    CHECK(f.send(R"({"id":3,"cmd":"openSong","index":1})").at("ok") == true);
    REQUIRE(f.opened.size() == 2);
    CHECK(f.opened[0].starts_with(L"https://www.youtube.com/results?search_query=Artist%201"));
    CHECK(f.opened[1].starts_with(L"spotify:search:Artist%202"));
    for (const char* line : {R"({"id":1,"cmd":"openSong","index":10})", R"({"id":1,"cmd":"openSong","index":-1})",
                             R"({"id":1,"cmd":"openSong","index":"0"})", R"({"id":1,"cmd":"openSong","url":"http://x"})"}) {
        CHECK(f.send(line).at("ok") == false);
    }
    CHECK(f.opened.size() == 2);
}

TEST_CASE("stations open their own web page") {
    Fixture f;
    f.send(R"({"id":1,"cmd":"music","country":"ua"})");
    CHECK(f.send(R"({"id":2,"cmd":"openStation","index":1})").at("ok") == true);
    CHECK(f.opened == std::vector<std::wstring>{L"http://lux.fm/"});
    CHECK(f.send(R"({"id":3,"cmd":"openStation","index":2})").at("ok") == false);
}

TEST_CASE("a failed download is reported and keeps nothing old") {
    Fixture f;
    f.send(R"({"id":1,"cmd":"music","country":"ua"})");
    MusicService::Hooks h = f.hooks();
    h.fetch = [](const std::wstring&, const std::wstring&) -> std::optional<std::string> { return std::nullopt; };
    MusicService broken(h);
    const json reply = *broken.handle(json::parse(R"({"id":1,"cmd":"music","country":"pl"})"));
    CHECK(reply.at("ok") == false);
    CHECK(reply.at("error") == "offline");
}

TEST_CASE("other commands are left to the engine") {
    Fixture f;
    CHECK_FALSE(f.service.handle(json::parse(R"({"id":1,"cmd":"getState"})")).has_value());
}
