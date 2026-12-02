#include "net.h"

#include <windows.h>
#include <winhttp.h>

#include <array>
#include <memory>

#include "installed_apps.h"

namespace wincust {

namespace {

constexpr size_t kMaxBytes = 512 * 1024;
constexpr std::array<const wchar_t*, 3> kHosts = {L"rss.marketingtools.apple.com", L"rss.applemarketingtools.com",
                                                  L"all.api.radio-browser.info"};

bool allowedHost(const std::wstring& host) {
    for (const wchar_t* h : kHosts) {
        if (host == h) return true;
    }
    // all.api.radio-browser.info hands requests to its mirrors, e.g. de1.api.radio-browser.info.
    return host.ends_with(L".api.radio-browser.info") && host.size() < 64;
}

struct Handle {
    HINTERNET h = nullptr;
    ~Handle() {
        if (h) WinHttpCloseHandle(h);
    }
};

}  // namespace

std::optional<std::string> httpsGet(const std::wstring& host, const std::wstring& path) {
    if (!allowedHost(host)) return std::nullopt;
    Handle session{WinHttpOpen(L"WinCust/0.2", WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, WINHTTP_NO_PROXY_NAME,
                               WINHTTP_NO_PROXY_BYPASS, 0)};
    if (!session.h) return std::nullopt;
    WinHttpSetTimeouts(session.h, 4000, 4000, 4000, 4000);
    DWORD protocols = WINHTTP_FLAG_SECURE_PROTOCOL_TLS1_2 | WINHTTP_FLAG_SECURE_PROTOCOL_TLS1_3;
    WinHttpSetOption(session.h, WINHTTP_OPTION_SECURE_PROTOCOLS, &protocols, sizeof(protocols));

    Handle connection{WinHttpConnect(session.h, host.c_str(), INTERNET_DEFAULT_HTTPS_PORT, 0)};
    if (!connection.h) return std::nullopt;
    Handle request{WinHttpOpenRequest(connection.h, L"GET", path.c_str(), nullptr, WINHTTP_NO_REFERER,
                                      WINHTTP_DEFAULT_ACCEPT_TYPES, WINHTTP_FLAG_SECURE)};
    if (!request.h) return std::nullopt;
    DWORD redirects = WINHTTP_OPTION_REDIRECT_POLICY_DISALLOW_HTTPS_TO_HTTP;
    WinHttpSetOption(request.h, WINHTTP_OPTION_REDIRECT_POLICY, &redirects, sizeof(redirects));
    if (!WinHttpSendRequest(request.h, WINHTTP_NO_ADDITIONAL_HEADERS, 0, WINHTTP_NO_REQUEST_DATA, 0, 0, 0) ||
        !WinHttpReceiveResponse(request.h, nullptr)) {
        return std::nullopt;
    }

    // After redirects: the answer must still come from an allowed host.
    DWORD length = 0;
    WinHttpQueryOption(request.h, WINHTTP_OPTION_URL, nullptr, &length);
    std::wstring url(length / sizeof(wchar_t) + 1, L'\0');
    if (!WinHttpQueryOption(request.h, WINHTTP_OPTION_URL, url.data(), &length)) return std::nullopt;
    url.resize(wcsnlen(url.c_str(), url.size()));
    URL_COMPONENTS parts{sizeof(parts)};
    wchar_t finalHost[256] = L"";
    parts.lpszHostName = finalHost;
    parts.dwHostNameLength = ARRAYSIZE(finalHost);
    if (!WinHttpCrackUrl(url.c_str(), 0, 0, &parts) || parts.nScheme != INTERNET_SCHEME_HTTPS ||
        !allowedHost(finalHost)) {
        return std::nullopt;
    }

    DWORD status = 0;
    DWORD size = sizeof(status);
    if (!WinHttpQueryHeaders(request.h, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, nullptr, &status, &size,
                             nullptr) ||
        status != 200) {
        return std::nullopt;
    }
    std::string body;
    for (;;) {
        DWORD available = 0;
        if (!WinHttpQueryDataAvailable(request.h, &available)) return std::nullopt;
        if (available == 0) break;
        if (body.size() + available > kMaxBytes) return std::nullopt;
        const size_t at = body.size();
        body.resize(at + available);
        DWORD read = 0;
        if (!WinHttpReadData(request.h, body.data() + at, available, &read)) return std::nullopt;
        body.resize(at + read);
    }
    return body;
}

bool spotifyInstalled() {
    HKEY key = nullptr;
    if (RegOpenKeyExW(HKEY_CLASSES_ROOT, L"spotify", 0, KEY_READ, &key) == ERROR_SUCCESS) {
        RegCloseKey(key);
        return true;
    }
    const auto packages = AppSources::windows().storePackages;
    if (RegOpenKeyExW(packages.first, packages.second.c_str(), 0, KEY_ENUMERATE_SUB_KEYS, &key) != ERROR_SUCCESS) return false;
    wchar_t name[256];
    bool found = false;
    for (DWORD i = 0; !found; ++i) {
        DWORD length = ARRAYSIZE(name);
        const LSTATUS result = RegEnumKeyExW(key, i, name, &length, nullptr, nullptr, nullptr, nullptr);
        if (result == ERROR_MORE_DATA) continue;
        if (result != ERROR_SUCCESS) break;
        found = std::wstring_view(name, length).starts_with(L"SpotifyAB.SpotifyMusic_");
    }
    RegCloseKey(key);
    return found;
}

}  // namespace wincust
