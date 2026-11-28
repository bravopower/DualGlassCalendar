#pragma once

#include <string>
#include <string_view>

namespace dgc {

/// Converts UTF-8 encoded text to UTF-16 std::wstring using Win32 MultiByteToWideChar.
[[nodiscard]] std::wstring Utf8ToWide(std::string_view utf8);

/// Converts UTF-16 std::wstring_view to UTF-8 std::string using Win32 WideCharToMultiByte.
[[nodiscard]] std::string WideToUtf8(std::wstring_view wide);

}  // namespace dgc
