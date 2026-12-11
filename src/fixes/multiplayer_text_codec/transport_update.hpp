#pragma once
#include "transport.hpp"
namespace rf::multiplayer_text_codec {
using TransportUpdate=std::vector<std::pair<std::string,std::optional<std::string>>>;
// Update only, for a lobby created with this protocol. Null is an SDK deletion,
// never an empty value, and must not be passed to native Create validation.
inline TransportUpdate encode_transport_update(std::span<const TextField> fields,PacketSpace space,
                                               std::span<const TextField> reserved={}){
    auto complete=encode_transport(fields,space,reserved);TransportUpdate update;
    update.reserve(30);
    for(auto& field:complete)update.emplace_back(std::move(field.first),std::move(field.second));
    // Cover the entire owned packet namespace, not the possibly stale local cache.
    // Metadata +29 private slots or10 reserved +metadata +19 search slots =30.
    for(unsigned index=first_packet_index(space);index<=29;++index){
        auto key=packet_key(space,index);
        if(std::none_of(update.begin(),update.end(),[&](const auto& f){return f.first==key;}))
            update.emplace_back(std::move(key),std::nullopt);
    }
    if(update.size()!=30)throw std::logic_error("Unexpected protocol update namespace");
    return update;
}
}
