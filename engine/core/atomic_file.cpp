#include "atomic_file.h"

#include <windows.h>

#include <fstream>
#include <iterator>

namespace wincust {

bool writeFileAtomic(const std::filesystem::path& path, std::string_view content) {
    std::filesystem::path temp = path;
    temp += L".tmp";

    const HANDLE file =
        CreateFileW(temp.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) return false;

    DWORD written = 0;
    const bool ok = WriteFile(file, content.data(), static_cast<DWORD>(content.size()), &written, nullptr) &&
                    written == content.size() && FlushFileBuffers(file);
    CloseHandle(file);

    if (ok && MoveFileExW(temp.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {  // safety: replaces a WinCust file with its new copy
        return true;
    }
    DeleteFileW(temp.c_str());  // safety: WinCust's own temp file
    return false;
}

std::optional<std::string> readFile(const std::filesystem::path& path) {
    std::ifstream in(path, std::ios::binary);
    if (!in) return std::nullopt;
    std::string content{std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
    if (in.bad()) return std::nullopt;
    return content;
}

}  // namespace wincust
