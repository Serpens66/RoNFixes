#pragma once
#include "transport_update.hpp"
#include "property_buffer.hpp"
namespace rf::multiplayer_text_codec {
// Both paths publish only a fully allocated native-owned array pair.
inline Properties write_transport(std::span<const TextField> fields,PacketSpace space,
                                  std::span<const TextField> reserved,ArrayAllocator allocator){
    auto complete=encode_transport(fields,space,reserved);auto views=field_views(complete);
    PropertyBuffer buffer(views,allocator);return buffer.release_to_native();
}
inline Properties write_transport_update(std::span<const TextField> fields,PacketSpace space,
                                         std::span<const TextField> reserved,ArrayAllocator allocator){
    auto complete=encode_transport_update(fields,space,reserved);
    std::vector<NullableProperty> views;views.reserve(complete.size());
    for(const auto& [key,value]:complete)
        views.emplace_back(key,value?std::optional<std::string_view>(*value):std::nullopt);
    PropertyBuffer buffer(views,allocator);return buffer.release_to_native();
}
}
