#pragma once
#include "native_search_writer.hpp"
namespace rf::multiplayer_text_codec {
// Shared audited argument conversion; no protocol or operation selection here.
inline std::array<std::string,9> native_public_reserved_arguments(
    int first,int second,int third,int type,const void* text5,const void* text6,
    const void* text7,const void* text8,int ninth) {
    if(!text5||!text6||!text7||!text8)throw std::invalid_argument("Missing reserved text");
    constexpr std::array<std::string_view,4> types{"","Global Chat","Xbox Chat","Game"};
    if(type<0||static_cast<std::size_t>(type)>=types.size())
        throw std::invalid_argument("Unaudited lobby type");
    const auto narrow=static_cast<const unsigned char*>(text7);
    const auto size=detail::native_word(narrow,16),capacity=detail::native_word(narrow,20);
    if(capacity<size)throw std::invalid_argument("Invalid native narrow string layout");
    const auto data=capacity<16?narrow:detail::native_pointer(narrow,0);
    if(size&&!data)throw std::invalid_argument("Null native narrow string");
    std::array<std::string,9> owned{
        std::to_string(first),std::to_string(second),std::to_string(third),std::string(types[type]),
        detail::native_wide_utf8(static_cast<const unsigned char*>(text5)),
        detail::native_wide_utf8(static_cast<const unsigned char*>(text6)),
        size?std::string(reinterpret_cast<const char*>(data),size):std::string{},
        detail::native_wide_utf8(static_cast<const unsigned char*>(text8)),std::to_string(ninth)};
    return owned;
}
// Semantic argument adapter, not a registered calling-convention hook.
inline Properties* write_native_public_arguments(Properties* output,const void* map,
    int first,int second,int third,int type,const void* text5,const void* text6,
    const void* text7,const void* text8,int ninth,std::size_t target_bytes,ArrayAllocator allocator) {
    const auto owned=native_public_reserved_arguments(first,second,third,type,text5,text6,text7,text8,ninth);
    std::array<std::string_view,9> views;
    for(std::size_t i=0;i<views.size();++i)views[i]=owned[i];
    return write_native_search_properties(output,map,views,target_bytes,allocator);
}
}
