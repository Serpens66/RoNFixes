#pragma once
#include "indexed_packets.hpp"
#include <algorithm>

namespace rf::multiplayer_text_codec {
inline constexpr std::array<std::string_view,10> reserved_search_keys{
    "number_key1","number_key2","number_key3","string_key4","string_key5",
    "string_key6","string_key7","string_key8","number_key9","string_key10"};
inline std::size_t reserved_search_index(std::string_view key) {
    return std::find(reserved_search_keys.begin(),reserved_search_keys.end(),key)-reserved_search_keys.begin();
}
struct SearchPacketParts {
    std::vector<TextField> reserved;
    std::vector<TextField> packets;
};
// New-format path only. Reserved values are opaque; EOP has no meaning here.
inline SearchPacketParts partition_search_properties(std::span<const TextField> input) {
    if (input.size()>30) throw std::length_error("Search property capacity exceeded");
    SearchPacketParts result;
    std::array<bool,10> seen{};
    for (const auto& field : input) {
        const auto index=reserved_search_index(field.first);
        if (index<seen.size()) {
            if (seen[index]) throw std::invalid_argument("Duplicate reserved search property");
            require_text(field.second);
            seen[index]=true;
            result.reserved.push_back(field);
        } else {
            packet_index(PacketSpace::search_data,field.first);
            result.packets.push_back(field);
        }
    }
    return result;
}
inline std::vector<std::pair<std::string,std::string>> encode_search_properties(
    std::span<const TextField> reserved, std::span<const TextField> fields,
    std::size_t target_bytes) {
    auto checked=partition_search_properties(reserved);
    if (!checked.packets.empty()) throw std::invalid_argument("Payload key in reserved input");
    auto packets=encode_indexed_packets(fields,target_bytes,PacketSpace::search_data);
    std::vector<std::pair<std::string,std::string>> output;
    output.reserve(reserved.size()+packets.size());
    for (const auto& [key,value]:reserved) output.emplace_back(key,value);
    for (auto& packet:packets) output.push_back(std::move(packet));
    return output;
}
struct DecodedSearchProperties {
    // Both sequences borrow input value storage. Mapping reserved names to game
    // attributes belongs to the audited native adapter, not this transport layer.
    std::vector<TextField> reserved;
    std::vector<TextField> fields;
};
inline DecodedSearchProperties decode_search_properties(std::span<const TextField> input) {
    auto parts=partition_search_properties(input);
    auto fields=decode_indexed_packets(parts.packets,PacketSpace::search_data);
    return {std::move(parts.reserved),std::move(fields)};
}
}
