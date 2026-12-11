#pragma once
#include "properties_result.hpp"
namespace rf::multiplayer_text_codec {
// Candidate adapter for the SDK's borrowed, NUL-terminated key/value arrays.
// Does not own/free either array. Native output remains unconstructed on invalid
// wire input. Valid framing is mandatory, including for an empty attribute map.
inline void* decode_wire_properties_result(void* output,const char* const* keys,
                                          const char* const* values,unsigned count,
                                          void (*initialize)(void*),ResultApi api) {
    if(count>30)throw std::length_error("Lobby property capacity exceeded");
    if(!count || !keys || !values)throw std::invalid_argument("Missing lobby properties");
    std::vector<TextField> properties;
    properties.reserve(count);
    std::optional<PacketSpace> space;
    for(unsigned i=0;i<count;++i) {
        if(!keys[i] || !values[i])throw std::invalid_argument("Null lobby property");
        const std::string_view key(keys[i]);
        PacketSpace current;
        if(reserved_search_index(key)<reserved_search_keys.size() || key.starts_with("string_key")) {
            current=PacketSpace::search_data;
            if(reserved_search_index(key)==reserved_search_keys.size())packet_index(current,key);
        } else {
            current=PacketSpace::private_data;
            packet_index(current,key);
        }
        if(space && *space!=current)throw std::invalid_argument("Mixed lobby property spaces");
        space=current;
        properties.emplace_back(key,std::string_view(values[i]));
    }
    if(*space==PacketSpace::search_data)
        return decode_search_properties_result(output,properties,initialize,api);
    return decode_private_properties_result(output,properties,initialize,api);
}
}
