#pragma once
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>

namespace wincust {

// Replaces the file in one step: readers see the old or the new content, never a mix.
bool writeFileAtomic(const std::filesystem::path& path, std::string_view content);
std::optional<std::string> readFile(const std::filesystem::path& path);

}  // namespace wincust
