#pragma once
#include "packets.hpp"
#include <array>
#include <optional>

namespace rf::multiplayer_text_codec {
enum class PacketSpace { private_data, search_data };
inline unsigned first_packet_index(PacketSpace space) {
    switch (space) {
    case PacketSpace::private_data: return 1;
    case PacketSpace::search_data: return 11;
    }
    throw std::invalid_argument("Unknown lobby property space");
}
inline std::string packet_key(PacketSpace space, unsigned index) {
    if (index < first_packet_index(space) || index > 30)
        throw std::invalid_argument("Invalid lobby packet index");
    return (space == PacketSpace::search_data ? "string_key" : "") + std::to_string(index);
}
inline unsigned packet_index(PacketSpace space, std::string_view key) {
    const auto first = first_packet_index(space);
    if (space == PacketSpace::search_data) {
        if (!key.starts_with("string_key")) throw std::invalid_argument("Invalid lobby packet key");
        key.remove_prefix(10);
    }
    if (key.empty() || key[0] == '0') throw std::invalid_argument("Invalid lobby packet number");
    unsigned index{};
    const auto parsed = std::from_chars(key.data(), key.data()+key.size(), index);
    if (parsed.ec != std::errc{} || parsed.ptr != key.data()+key.size() || index < first || index > 30)
        throw std::invalid_argument("Invalid lobby packet number");
    return index;
}
inline std::vector<std::pair<std::string,std::string>> encode_indexed_packets(
    std::span<const TextField> fields, std::size_t target_bytes, PacketSpace space) {
    auto index = first_packet_index(space);
    auto packets = encode_packets(fields, target_bytes, 31-index);
    std::vector<std::pair<std::string,std::string>> properties;
    properties.reserve(packets.size());
    for (auto& value : packets) properties.emplace_back(packet_key(space,index++),std::move(value));
    return properties;
}
// Payload properties only. A caller must separate reserved search fields first.
// Native getters do not promise enumeration order; index numerically, not lexically.
inline std::vector<TextField> decode_indexed_packets(std::span<const TextField> properties,
                                                    PacketSpace space) {
    const auto first = first_packet_index(space);
    const auto slots = 31-first;
    if (properties.size() > slots) throw std::length_error("Too many lobby packet properties");
    std::array<std::optional<std::string_view>,30> indexed{};
    for (const auto& [key,value] : properties) {
        auto& entry = indexed[packet_index(space,key)-first];
        if (entry) throw std::invalid_argument("Duplicate lobby packet index");
        entry=value;
    }
    std::vector<std::string_view> ordered;
    for (unsigned i=0;i<slots;++i) {
        if (!indexed[i]) throw std::invalid_argument("Missing lobby packet index");
        ordered.push_back(*indexed[i]);
        if (*indexed[i] == "EOP") return decode_packets(ordered,slots);
    }
    throw std::invalid_argument("Missing lobby packet terminator");
}
}
