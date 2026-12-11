#pragma once
#include "decode_result.hpp"
#include "search_packets.hpp"
#include "text_validation.hpp"

namespace rf::multiplayer_text_codec {
inline void* decode_private_properties_result(void* output, std::span<const TextField> properties,
                                              void (*initialize)(void*), ResultApi api) {
    auto fields=decode_indexed_packets(properties,PacketSpace::private_data);
    validate_utf8_fields(fields);
    return detail::construct_result(output,fields,initialize,api);
}
inline void* decode_search_properties_result(void* output, std::span<const TextField> properties,
                                             void (*initialize)(void*), ResultApi api) {
    auto decoded=decode_search_properties(properties);
    std::vector<TextField> fields;
    fields.reserve(decoded.reserved.size()+decoded.fields.size());
    // Vanilla omits empty reserved values. Packed fields are applied afterwards,
    // retaining the observed packed-over-reserved precedence on overlapping names.
    for (const auto& field:decoded.reserved) if (!field.second.empty()) fields.push_back(field);
    fields.insert(fields.end(),decoded.fields.begin(),decoded.fields.end());
    validate_utf8_fields(fields);
    return detail::construct_result(output,fields,initialize,api);
}
}
