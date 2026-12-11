#pragma once
#include "unicode.hpp"
#include "wide_result.hpp"

namespace rf::multiplayer_text_codec {
// This strict adapter is for validated UTF8 transport. Selection against legacy
// byte encodings and converter state handling remain the caller's responsibility.
inline void* decode_unicode_result(void* unconstructed_output, std::string_view input, WideResultApi api) {
    const auto utf16 = utf8_to_utf16(input);
    // wchar_t and char16_t are distinct types even on Windows. Copy code units
    // instead of accessing a char16_t buffer through an aliased wchar_t pointer.
    const std::wstring wide(utf16.begin(), utf16.end());
    return construct_wide_result(unconstructed_output, wide, api);
}
}
