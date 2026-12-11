#pragma once
#include "property_buffer.hpp"
#include "search_packets.hpp"
#include "text_validation.hpp"
namespace rf::multiplayer_text_codec {
namespace detail {
inline Properties copy_wire_properties(const std::vector<std::pair<std::string,std::string>>& owned,
                                       ArrayAllocator allocator) {
    std::vector<Property> views;
    views.reserve(owned.size());
    for (const auto& [key,value]:owned) views.emplace_back(key,value);
    PropertyBuffer buffer(views,allocator);
    return buffer.release_to_native();
}
}
// Return only fully built arrays. The caller must not publish partial output.
inline Properties write_private_properties(std::span<const TextField> fields,
                                           std::size_t target_bytes, ArrayAllocator allocator) {
    validate_utf8_fields(fields);
    auto owned=encode_indexed_packets(fields,target_bytes,PacketSpace::private_data);
    return detail::copy_wire_properties(owned,allocator);
}
inline Properties write_search_properties(std::span<const TextField> reserved,
                                          std::span<const TextField> fields,
                                          std::size_t target_bytes, ArrayAllocator allocator) {
    validate_utf8_fields(reserved);
    validate_utf8_fields(fields);
    auto owned=encode_search_properties(reserved,fields,target_bytes);
    return detail::copy_wire_properties(owned,allocator);
}
}
