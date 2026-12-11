#pragma once
#include "transport_result.hpp"
#include "cache_protocol_hooks.hpp"
namespace rf::multiplayer_text_codec {
// Selection of a marked game payload happens before this call. The metadata
// belongs to the completed native map, not to partially parsed input.
inline void* decode_tracked_transport_result(void* output,std::span<const TextField> properties,
        PacketSpace space,void (*initialize)(void*),ResultApi api,
        void (*publish)(const void*)=mark_native_cache_protocol){
    decode_transport_result(output,properties,space,initialize,api);
    NativeResult owned(output,api);
    // The protocol destruction hook must be active: it also removes metadata
    // if publication throws after inserting it. Caller owns the map only on return.
    publish(output);
    return owned.release_to_native();
}
}
