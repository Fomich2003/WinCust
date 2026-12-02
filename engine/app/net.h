#pragma once
#include <optional>
#include <string>

namespace wincust {

// One HTTPS GET to a fixed host, with short timeouts and a size limit. nullopt on any error or a non-200 answer.
// Redirects are followed only to hosts in the allowed list.
std::optional<std::string> httpsGet(const std::wstring& host, const std::wstring& path);

// Is the Spotify desktop or Store app installed for this user?
bool spotifyInstalled();

}  // namespace wincust
