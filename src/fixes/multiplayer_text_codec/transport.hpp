#pragma once
#include "protocol.hpp"
#include "search_packets.hpp"
#include "text_validation.hpp"
namespace rf::multiplayer_text_codec {
using OwnedFields=std::vector<std::pair<std::string,std::string>>;
struct TransportResult {OwnedFields reserved,fields;};
inline std::size_t value_limit(PacketSpace space){return space==PacketSpace::search_data?256:1000;}
inline std::size_t total_limit(PacketSpace space){return space==PacketSpace::search_data?1024:4096;}
// Current documented service budgets. UTF16 units conservatively bound characters.
inline void validate_transport_bag(std::span<const TextField> properties,PacketSpace space){
    if(properties.size()>30)throw std::length_error("Lobby property count exceeded");
    validate_utf8_fields(properties);std::size_t bytes=0;
    for(std::size_t i=0;i<properties.size();++i){
        const auto& [key,value]=properties[i];
        if(utf8_to_utf16(key).size()>30 || utf8_to_utf16(value).size()>value_limit(space))
            throw std::length_error("Lobby property length exceeded");
        if(value.size()>total_limit(space)-bytes)throw std::length_error("Lobby property byte budget exceeded");
        bytes+=value.size();
        for(std::size_t j=0;j<i;++j)if(properties[j].first==key)throw std::invalid_argument("Duplicate lobby property");
    }
}
inline std::vector<TextField> field_views(const OwnedFields& owned){
    std::vector<TextField> views;views.reserve(owned.size());
    for(const auto& f:owned)views.emplace_back(f.first,f.second);return views;
}
inline OwnedFields encode_transport(std::span<const TextField> fields,PacketSpace space,
                                   std::span<const TextField> reserved={}){
    validate_utf8_fields(fields);
    if(space==PacketSpace::private_data && !reserved.empty())throw std::invalid_argument("Private reserved fields");
    auto checked=partition_search_properties(reserved);
    if(!checked.packets.empty())throw std::invalid_argument("Nonreserved search field");
    if(space==PacketSpace::search_data && reserved.size()!=10)throw std::invalid_argument("Incomplete reserved search fields");
    std::size_t raw=0;
    for(const auto& [key,value]:fields)for(auto text:{key,value}){
        if(text.size()>total_limit(space)-raw)throw std::length_error("Lobby payload too large");raw+=text.size();
    }
    OwnedFields result;for(const auto& f:reserved)result.emplace_back(f.first,f.second);
    result.emplace_back(protocol_key(space),protocol_version);
    auto payload=encode_payload(fields);unsigned index=first_packet_index(space);
    for(std::size_t start=0;start<payload.size();){
        auto end=std::min(start+value_limit(space)-1,payload.size());
        // Split only between UTF8 scalars; records themselves may span packets.
        while(end<payload.size() && (static_cast<unsigned char>(payload[end])&0xc0)==0x80)--end;
        if(end==start)throw std::logic_error("Invalid packet capacity");
        if(result.size()>=29)throw std::length_error("No lobby terminator slot");
        // Prefix prevents a text fragment equal to EOP from becoming a terminator.
        result.emplace_back(packet_key(space,index++),"D"+payload.substr(start,end-start));start=end;
    }
    result.emplace_back(packet_key(space,index),"EOP");
    validate_transport_bag(field_views(result),space);return result;
}
inline TransportResult decode_transport(std::span<const TextField> properties,PacketSpace space){
    if(select_protocol(properties,space,true)!=Protocol::version1)throw std::invalid_argument("Unsupported lobby protocol");
    validate_transport_bag(properties,space);
    std::array<std::optional<std::string_view>,30> packets{};TransportResult result;
    const auto first=first_packet_index(space);
    for(const auto& field:properties){
        if(field.first==protocol_key(space))continue;
        if(space==PacketSpace::search_data && reserved_search_index(field.first)<10){
            result.reserved.emplace_back(field.first,field.second);continue;
        }
        packets[packet_index(space,field.first)-first]=field.second;
    }
    std::string payload;bool ended=false;
    for(unsigned i=0;i<31-first;++i){
        if(!packets[i])throw std::invalid_argument("Missing lobby fragment");
        auto value=*packets[i];if(value=="EOP"){ended=true;break;}
        if(!value.starts_with("D") || value.size()==1)throw std::invalid_argument("Invalid lobby fragment");
        payload.append(value.substr(1));
    }
    if(!ended)throw std::invalid_argument("Missing lobby terminator");
    auto fields=decode_payload(payload);validate_utf8_fields(fields);
    for(const auto& field:fields)result.fields.emplace_back(field.first,field.second);
    return result;
}
}
