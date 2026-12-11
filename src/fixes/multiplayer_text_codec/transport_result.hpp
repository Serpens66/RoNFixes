#pragma once
#include "transport.hpp"
#include "decode_result.hpp"
namespace rf::multiplayer_text_codec {
// Caller supplies unconstructed return storage and the audited native API table.
// Metadata never enters the native attribute map; parse everything before init.
inline void* decode_transport_result(void* output,std::span<const TextField> properties,
                                     PacketSpace space,void (*initialize)(void*),ResultApi api){
    auto decoded=decode_transport(properties,space);
    std::vector<TextField> fields;fields.reserve(decoded.reserved.size()+decoded.fields.size());
    // Preserve native omission of empty reserved values and payload precedence.
    for(const auto& field:decoded.reserved)if(!field.second.empty())fields.emplace_back(field.first,field.second);
    for(const auto& field:decoded.fields)fields.emplace_back(field.first,field.second);
    return detail::construct_result(output,fields,initialize,api);
}
}
