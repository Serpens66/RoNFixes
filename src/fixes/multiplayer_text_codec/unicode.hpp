#pragma once
#include <cstdint>
#include <stdexcept>
#include <string>
#include <string_view>

namespace rf::multiplayer_text_codec {
// Strict Unicode only. Legacy surrogate-byte compatibility belongs to the
// versioned transport adapter, not to these conversions. NUL remains data here.
inline std::string utf16_to_utf8(std::u16string_view input) {
    std::string output;
    for (std::size_t i = 0; i < input.size(); ++i) {
        std::uint32_t scalar = input[i];
        if (scalar >= 0xd800 && scalar <= 0xdbff) {
            if (++i == input.size() || input[i] < 0xdc00 || input[i] > 0xdfff)
                throw std::range_error("Unpaired UTF16 high surrogate");
            scalar = 0x10000 + ((scalar - 0xd800) << 10) + (input[i] - 0xdc00);
        } else if (scalar >= 0xdc00 && scalar <= 0xdfff) {
            throw std::range_error("Unpaired UTF16 low surrogate");
        }
        if (scalar < 0x80) {
            output.push_back(static_cast<char>(scalar));
        } else if (scalar < 0x800) {
            output.push_back(static_cast<char>(0xc0 | (scalar >> 6)));
            output.push_back(static_cast<char>(0x80 | (scalar & 0x3f)));
        } else if (scalar < 0x10000) {
            output.push_back(static_cast<char>(0xe0 | (scalar >> 12)));
            output.push_back(static_cast<char>(0x80 | ((scalar >> 6) & 0x3f)));
            output.push_back(static_cast<char>(0x80 | (scalar & 0x3f)));
        } else {
            output.push_back(static_cast<char>(0xf0 | (scalar >> 18)));
            output.push_back(static_cast<char>(0x80 | ((scalar >> 12) & 0x3f)));
            output.push_back(static_cast<char>(0x80 | ((scalar >> 6) & 0x3f)));
            output.push_back(static_cast<char>(0x80 | (scalar & 0x3f)));
        }
    }
    return output;
}

inline std::u16string utf8_to_utf16(std::string_view input) {
    std::u16string output;
    for (std::size_t i = 0; i < input.size();) {
        const auto first = static_cast<unsigned char>(input[i++]);
        std::uint32_t scalar;
        std::uint32_t minimum;
        unsigned trailing;
        if (first < 0x80) { scalar = first; minimum = 0; trailing = 0; }
        else if (first >= 0xc2 && first <= 0xdf) { scalar = first & 0x1f; minimum = 0x80; trailing = 1; }
        else if (first >= 0xe0 && first <= 0xef) { scalar = first & 0x0f; minimum = 0x800; trailing = 2; }
        else if (first >= 0xf0 && first <= 0xf4) { scalar = first & 7; minimum = 0x10000; trailing = 3; }
        else throw std::range_error("Invalid UTF8 leading byte");
        if (trailing > input.size() - i) throw std::range_error("Truncated UTF8 sequence");
        for (unsigned j = 0; j < trailing; ++j) {
            const auto byte = static_cast<unsigned char>(input[i++]);
            if ((byte & 0xc0) != 0x80) throw std::range_error("Invalid UTF8 continuation");
            scalar = (scalar << 6) | (byte & 0x3f);
        }
        if (scalar < minimum || scalar > 0x10ffff || (scalar >= 0xd800 && scalar <= 0xdfff))
            throw std::range_error("Invalid UTF8 scalar");
        if (scalar < 0x10000) output.push_back(static_cast<char16_t>(scalar));
        else {
            scalar -= 0x10000;
            output.push_back(static_cast<char16_t>(0xd800 + (scalar >> 10)));
            output.push_back(static_cast<char16_t>(0xdc00 + (scalar & 0x3ff)));
        }
    }
    return output;
}
}
