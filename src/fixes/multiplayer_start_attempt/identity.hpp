#pragma once
#include <optional>
#include <string>
#include <string_view>

namespace rf::multiplayer_start_attempt {
// Vanilla's codecvt writes a single 16-bit word per decoded value, even above
// U+FFFF. Accept only canonical BMP scalar encodings, where that result is
// unambiguous. Failure means unavailable evidence, NEVER a mismatching lobby.
inline std::optional<std::wstring> decode_lobby_id(std::string_view bytes) {
    std::wstring result;
    for (std::size_t pos = 0; pos < bytes.size();) {
        const auto first = static_cast<unsigned char>(bytes[pos++]);
        unsigned value{}, remaining{}, minimum{};
        if (first < 0x80) value = first;
        else if (first >= 0xc2 && first <= 0xdf) {
            value = first & 0x1f; remaining = 1; minimum = 0x80;
        } else if (first >= 0xe0 && first <= 0xef) {
            value = first & 0x0f; remaining = 2; minimum = 0x800;
        } else return std::nullopt;
        if (remaining > bytes.size() - pos) return std::nullopt;
        while (remaining--) {
            const auto next = static_cast<unsigned char>(bytes[pos++]);
            if ((next & 0xc0) != 0x80) return std::nullopt;
            value = (value << 6) | (next & 0x3f);
        }
        if (value < minimum || (value >= 0xd800 && value <= 0xdfff)) return std::nullopt;
        result.push_back(static_cast<wchar_t>(value));
    }
    return result;
}
}
