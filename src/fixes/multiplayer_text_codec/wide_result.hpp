#pragma once
#include <cstdint>
#include <cstring>
#include <stdexcept>
#include <string_view>

namespace rf::multiplayer_text_codec {
struct WideResultApi {
    void (*assign)(void*, const wchar_t*, unsigned);
    void (*destroy)(void*);
};

// Output is unconstructed native return storage, never an existing string.
// Bind the audited EE2024 assign/destructor, not this module's STL allocator.
inline void* construct_wide_result(void* output, std::wstring_view text, WideResultApi api) {
    static_assert(sizeof(wchar_t) == 2);
    if (text.size() > 0x7ffffffeU)
        throw std::length_error("Native wide string length exceeded");
    struct String {
        wchar_t storage[8]{};
        std::uint32_t size{};
        std::uint32_t capacity{7};
    } temporary;
    static_assert(sizeof(String) == 24);
    struct Cleanup {
        String& value;
        WideResultApi api;
        bool owns{true};
        ~Cleanup() { if (owns) api.destroy(&value); }
    } cleanup{temporary, api};
    api.assign(&temporary, text.empty() ? L"" : text.data(), static_cast<unsigned>(text.size()));
    // Original from_bytes also transfers all 24 bytes into unconstructed return
    // storage. SSO has inline bytes; heap storage has no pointer back to the object.
    std::memcpy(output, &temporary, sizeof temporary);
    cleanup.owns = false;
    return output;
}
}
