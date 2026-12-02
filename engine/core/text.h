#pragma once
#include <windows.h>

#include <algorithm>
#include <string>
#include <string_view>

namespace wincust {

std::string toUtf8(std::wstring_view text);
std::wstring toWide(std::string_view text);
// Empty when the value is missing or is not text.
std::wstring readRegText(HKEY root, const wchar_t* key, const wchar_t* name);

}  // namespace wincust
