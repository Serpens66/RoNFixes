#pragma once
#include "native_public_arguments.hpp"
#include "transport_buffer.hpp"
namespace rf::multiplayer_text_codec {
enum class TransportOperation { create, update };
// Live audited x86 wide-map input only. The caller must select a game lobby
// and a newly marked protocol session before calling this candidate adapter.
inline Properties* write_native_transport(Properties* output,const void* map,
    PacketSpace space,TransportOperation operation,
    std::span<const std::string_view> reserved_values,ArrayAllocator allocator){
    if(!output||!map)throw std::invalid_argument("Missing native writer object");
    if(space!=PacketSpace::private_data&&space!=PacketSpace::search_data)
        throw std::invalid_argument("Unknown lobby property space");
    if(operation!=TransportOperation::create&&operation!=TransportOperation::update)
        throw std::invalid_argument("Unknown transport operation");
    const bool search=space==PacketSpace::search_data;
    if(reserved_values.size()!=(search?9u:0u))
        throw std::invalid_argument("Wrong native reserved argument count");
    const auto head=detail::native_pointer(map,4);
    if(!head)throw std::invalid_argument("Missing native map head");
    OwnedFields owned;std::string name;
    for(auto node=detail::native_pointer(head,0);node!=head;node=detail::native_pointer(node,0)){
        if(!node)throw std::invalid_argument("Null native map node");
        auto key=detail::native_wide_utf8(node+8);
        auto value=detail::native_wide_utf8(node+32);
        if(search&&key=="name")name=std::move(value);
        else owned.emplace_back(std::move(key),std::move(value));
    }
    std::array<TextField,10> reserved{};
    if(search){
        for(std::size_t i=0;i<9;++i)reserved[i]={reserved_search_keys[i],reserved_values[i]};
        reserved[9]={reserved_search_keys[9],name};
    }
    const auto fields=field_views(owned);
    const auto metadata=search?std::span<const TextField>(reserved):std::span<const TextField>{};
    // Build first: no output publication or mutation of the input map on failure.
    auto complete=operation==TransportOperation::create
        ?write_transport(fields,space,metadata,allocator)
        :write_transport_update(fields,space,metadata,allocator);
    *output=complete;return output;
}
// Exact public-constructor semantic arguments; operation comes from its caller.
inline Properties* write_native_transport_public_arguments(Properties* output,const void* map,
    int first,int second,int third,int type,const void* text5,const void* text6,
    const void* text7,const void* text8,int ninth,TransportOperation operation,ArrayAllocator allocator){
    // The bridge must forward chat to Vanilla before reaching this function.
    if(type!=3)throw std::invalid_argument("Marked transport requires a game lobby");
    const auto owned=native_public_reserved_arguments(first,second,third,type,text5,text6,text7,text8,ninth);
    std::array<std::string_view,9> views;
    for(std::size_t i=0;i<views.size();++i)views[i]=owned[i];
    return write_native_transport(output,map,PacketSpace::search_data,operation,views,allocator);
}
}
