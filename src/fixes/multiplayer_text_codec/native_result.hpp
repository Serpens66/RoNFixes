#pragma once
#include <cstdint>
#include <stdexcept>
#include <string_view>
#include <utility>

namespace rf::multiplayer_text_codec {
// Adapters bind the audited EE2024 routines; native allocations never enter our STL.
struct ResultApi {
    void (*destroy_map)(void*);
    void (*destroy_pair)(void*);
    void (*assign)(void*, const char*, unsigned);
    void* (*index)(void*, const void*);
};
class NativeResult {
public:
    // Adopts an already fully constructed native map. The adapter table must be valid.
    NativeResult(void* constructed_map, ResultApi api) noexcept : map_(constructed_map), api_(api) {}
    NativeResult(const NativeResult&) = delete;
    NativeResult& operator=(const NativeResult&) = delete;
    ~NativeResult() { if (map_) api_.destroy_map(map_); }

    void set(std::string_view key, std::string_view value) {
        if (!map_) throw std::logic_error("Native result ownership already released");
        if (key.size() > 0x7fffffffU || value.size() > 0x7fffffffU)
            throw std::length_error("Native string length exceeded");
        // Keep the temporary key native-owned even if insertion or assignment throws.
        Pair temporary;
        struct Cleanup {
            Pair& pair;
            ResultApi& api;
            ~Cleanup() { api.destroy_pair(&pair); }
        } cleanup{temporary, api_};
        api_.assign(&temporary.key, key.empty() ? "" : key.data(), static_cast<unsigned>(key.size()));
        auto target = api_.index(map_, &temporary.key);
        api_.assign(target, value.empty() ? "" : value.data(), static_cast<unsigned>(value.size()));
    }
    // No bytewise map move: its final storage is supplied by the native caller.
    void* release_to_native() noexcept { return std::exchange(map_, nullptr); }

private:
    struct String {
        char storage[16]{};
        std::uint32_t size{};
        std::uint32_t capacity{15};
    };
    struct Pair { String key; String value; };
    static_assert(sizeof(String) == 24 && sizeof(Pair) == 48);
    void* map_;
    ResultApi api_;
};
}
