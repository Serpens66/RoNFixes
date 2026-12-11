#pragma once
#include <cstdint>
namespace rf::multiplayer_text_codec {
// Only for the four audited receive consumers: their temporary map is destroyed
// immediately after the call. Never use this for an arbitrary borrowed map.
inline void* consume_native_search_cache(std::uintptr_t base,void* destination,void* temporary){
    return reinterpret_cast<void*(__thiscall*)(void*,void*)>(base+0x10660)(destination,temporary);
}
inline void consume_native_private_cache(std::uintptr_t base,void* lobby,void* temporary){
    auto bytes=static_cast<unsigned char*>(lobby);
    // Preserve SetPrivateAttributes' invalidation; native move requires no new allocation.
    bytes[0xd0]=1;
    consume_native_search_cache(base,bytes+0xd4,temporary);
}
}
