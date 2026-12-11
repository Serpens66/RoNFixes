#pragma once
#include "property_writer.hpp"
#include "unicode.hpp"
#include <cstdint>
namespace rf::multiplayer_text_codec {
namespace detail {
inline std::uint32_t native_word(const void* p,std::size_t offset) {
    std::uint32_t value;std::memcpy(&value,static_cast<const unsigned char*>(p)+offset,4);return value;
}
inline const unsigned char* native_pointer(const void* p,std::size_t offset) {
    static_assert(sizeof(void*)==4);
    return reinterpret_cast<const unsigned char*>(native_word(p,offset));
}
inline std::string native_wide_utf8(const unsigned char* text) {
    const auto size=native_word(text,16),capacity=native_word(text,20);
    if(capacity<size)throw std::invalid_argument("Invalid native wide string layout");
    const auto data=capacity<8?text:native_pointer(text,0);
    if(size&&!data)throw std::invalid_argument("Null native wide string");
    // Copy code units: do not alias wchar_t or import the foreign STL object.
    std::u16string units(size,u'\0');
    if(size)std::memcpy(units.data(),data,std::size_t(size)*2);
    return utf16_to_utf8(units);
}
}
// Exact audited x86 map/string layout only; input must be a live native map.
// No arbitrary pointer validation, ownership transfer or game/chat inference.
inline Properties* write_native_private_properties(Properties* output,const void* map,
                                                   std::size_t target_bytes,ArrayAllocator allocator) {
    if(!output||!map)throw std::invalid_argument("Missing native writer object");
    const auto head=detail::native_pointer(map,4);
    if(!head)throw std::invalid_argument("Missing native map head");
    std::vector<std::pair<std::string,std::string>> owned;
    for(auto node=detail::native_pointer(head,0);node!=head;node=detail::native_pointer(node,0)) {
        if(!node)throw std::invalid_argument("Null native map node");
        owned.emplace_back(detail::native_wide_utf8(node+8),detail::native_wide_utf8(node+32));
    }
    std::vector<TextField> fields;fields.reserve(owned.size());
    for(const auto& item:owned)fields.emplace_back(item.first,item.second);
    // Publication is the final nonthrowing operation; original destructor owns arrays afterward.
    auto complete=write_private_properties(fields,target_bytes,allocator);
    *output=complete;
    return output;
}
}
