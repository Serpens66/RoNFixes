#pragma once
#include "native_private_writer.hpp"
namespace rf::multiplayer_text_codec {
// Candidate adapter for an audited live x86 map. The ABI bridge must supply
// the first nine reserved values in reserved_search_keys order, already UTF-8.
// It still owns game/chat selection and operation-failure completion.
inline Properties* write_native_search_properties(Properties* output,const void* map,
    const std::array<std::string_view,9>& reserved_values,
    std::size_t target_bytes,ArrayAllocator allocator) {
    if(!output||!map)throw std::invalid_argument("Missing native writer object");
    const auto head=detail::native_pointer(map,4);
    if(!head)throw std::invalid_argument("Missing native map head");
    std::string name;
    std::vector<std::pair<std::string,std::string>> owned;
    for(auto node=detail::native_pointer(head,0);node!=head;node=detail::native_pointer(node,0)) {
        if(!node)throw std::invalid_argument("Null native map node");
        auto key=detail::native_wide_utf8(node+8);
        auto value=detail::native_wide_utf8(node+32);
        if(key=="name")name=std::move(value);
        else owned.emplace_back(std::move(key),std::move(value));
    }
    std::array<TextField,10> reserved;
    for(std::size_t i=0;i<reserved_values.size();++i)
        reserved[i]={reserved_search_keys[i],reserved_values[i]};
    // Reserve slot10 even when name is absent; payload numbering starts at11.
    reserved[9]={reserved_search_keys[9],name};
    std::vector<TextField> fields;fields.reserve(owned.size());
    for(const auto& item:owned)fields.emplace_back(item.first,item.second);
    auto complete=write_search_properties(reserved,fields,target_bytes,allocator);
    *output=complete;
    return output;
}
}
