#pragma once
#include "native_result.hpp"
#include "packets.hpp"

namespace rf::multiplayer_text_codec {
// Output is unconstructed caller storage, not an existing map. The initializer
// must either return a complete map or clean up its own failed construction.
namespace detail {
inline void* construct_result(void* output, std::span<const TextField> fields,
                              void (*initialize)(void*), ResultApi api) {
    for (const auto& [key, value] : fields) {
        if (key.size() > 0x7fffffffU || value.size() > 0x7fffffffU)
            throw std::length_error("Native string length exceeded");
    }
    initialize(output);
    NativeResult result(output, api);
    for (const auto& [key, value] : fields) result.set(key, value);
    return result.release_to_native();
}
} // namespace detail
inline void* decode_result(void* output, std::string_view payload,
                           void (*initialize)(void*), ResultApi api) {
    auto fields = decode_payload(payload);
    return detail::construct_result(output, fields, initialize, api);
}
inline void* decode_packets_result(void* output, std::span<const std::string_view> packets,
                                   std::size_t available_slots,
                                   void (*initialize)(void*), ResultApi api) {
    // Parse the whole sequence before constructing even an empty native result.
    auto fields = decode_packets(packets, available_slots);
    return detail::construct_result(output, fields, initialize, api);
}
}
