#pragma once
#include "indexed_packets.hpp"
namespace rf::multiplayer_text_codec {
// Separate property keys: never infer the protocol from user-controlled payload text.
// Native private keys are decimal; native public string slots start at4.
inline constexpr std::string_view private_protocol_key="RoNFixes.Protocol";
inline constexpr std::string_view search_protocol_key="string_key1";
inline constexpr std::string_view protocol_version="RoNFixes/1";
enum class Protocol { legacy, version1, unsupported, malformed };
inline std::string_view protocol_key(PacketSpace space){
    switch(space){case PacketSpace::private_data:return private_protocol_key;
    case PacketSpace::search_data:return search_protocol_key;}
    throw std::invalid_argument("Unknown lobby property space");
}
// Selection only. Versioned data still requires complete framing/UTF8 validation.
// The caller obtains game/chat from the audited operation, never the property keys.
inline Protocol select_protocol(std::span<const TextField> properties,PacketSpace space,bool game){
    if(!game)return Protocol::legacy;
    const auto key=protocol_key(space);std::optional<std::string_view> marker;
    for(const auto& field:properties)if(field.first==key){
        if(marker)return Protocol::malformed;
        marker=field.second;
    }
    if(!marker)return Protocol::legacy;
    if(properties.size()>30 || marker->empty() || marker->find('\0')!=marker->npos)return Protocol::malformed;
    // Unknown versions must not fall back to the ambiguous legacy decoder.
    return *marker==protocol_version?Protocol::version1:Protocol::unsupported;
}
}
