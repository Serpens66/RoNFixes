#pragma once
#include <charconv>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace rf::multiplayer_text_codec {
using TextField = std::pair<std::string_view, std::string_view>;
// Candidate payload framing only: outer property keys, splitting and negotiation are separate.
inline constexpr std::string_view payload_magic = "RoNFixes/1;";
inline void require_text(std::string_view s) {
    if (s.find('\0') != s.npos) throw std::invalid_argument("Embedded NUL in lobby text");
}
inline std::string encode_payload(std::span<const TextField> fields) {
    std::string out(payload_magic);
    auto number = [&](std::size_t n) { out += std::to_string(n); out += ':'; };
    number(fields.size());
    for (const auto& [key, value] : fields) {
        require_text(key); require_text(value);
        number(key.size()); number(value.size());
        out.append(key); out.append(value);
    }
    return out;
}

// Returned views borrow the input. No native result is modified before full validation.
inline std::vector<TextField> decode_payload(std::string_view input) {
    require_text(input);
    if (!input.starts_with(payload_magic)) throw std::invalid_argument("Unknown lobby text format");
    input.remove_prefix(payload_magic.size());
    auto number = [&]() {
        const auto end = input.find(':');
        if (end == input.npos || end == 0 || (end > 1 && input[0] == '0'))
            throw std::invalid_argument("Invalid lobby text length");
        std::size_t n{};
        auto parsed = std::from_chars(input.data(), input.data() + end, n);
        if (parsed.ec != std::errc{} || parsed.ptr != input.data() + end)
            throw std::invalid_argument("Invalid lobby text length");
        input.remove_prefix(end + 1);
        return n;
    };
    const auto count = number();
    // Every record needs at least two one-digit lengths and their colons.
    if (count > input.size() / 4) throw std::invalid_argument("Truncated lobby text records");
    std::vector<TextField> fields;
    fields.reserve(count);
    for (std::size_t i = 0; i < count; ++i) {
        const auto key_size = number();
        const auto value_size = number();
        if (key_size > input.size()) throw std::invalid_argument("Truncated lobby text key");
        auto key = input.substr(0, key_size);
        input.remove_prefix(key_size);
        if (value_size > input.size()) throw std::invalid_argument("Truncated lobby text value");
        auto value = input.substr(0, value_size);
        input.remove_prefix(value_size);
        fields.emplace_back(key, value);
    }
    if (!input.empty()) throw std::invalid_argument("Trailing lobby text data");
    return fields;
}
}
