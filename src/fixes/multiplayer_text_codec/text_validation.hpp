#pragma once
#include "payload.hpp"
#include "unicode.hpp"

namespace rf::multiplayer_text_codec {
// Apply only to the new UTF8 transport. Historical byte encodings require an
// explicit legacy path; they must never silently pass this native boundary.
inline void validate_utf8_fields(std::span<const TextField> fields) {
    for (const auto& [key, value] : fields) {
        require_text(key);
        require_text(value);
        (void)utf8_to_utf16(key);
        (void)utf8_to_utf16(value);
    }
}
}
