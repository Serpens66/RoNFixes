#include "sentinel.hpp"
#include <array>
#include <cstring>
#include <stdexcept>
#include <string_view>
namespace rf::multiplayer_text_codec {
namespace {
void preserve_reserved_value(safetyhook::Context& c) noexcept {
    if (!(c.eax & 0xff)) return;
    // Native key string is live in this decoder frame; no allocation or callbacks here.
    const auto key=reinterpret_cast<const unsigned char*>(c.ebp-0x5c);
    const auto size=*reinterpret_cast<const unsigned*>(key+16);
    const auto capacity=*reinterpret_cast<const unsigned*>(key+20);
    if (size>12 || capacity<size) return;
    const auto data=capacity<16?reinterpret_cast<const char*>(key):*reinterpret_cast<const char* const*>(key);
    constexpr std::array<std::string_view,10> reserved{
        "number_key1","number_key2","number_key3","string_key4","string_key5",
        "string_key6","string_key7","string_key8","number_key9","string_key10"};
    for (const auto field:reserved) if (size==field.size() && std::memcmp(data,field.data(),size)==0) {
        // Resume the original reserved-key branch instead of the premature EOP exit.
        c.eax &= ~0xffu;
        return;
    }
}
}
bool sentinel_supported(const BuildIdentity& i) {return i.machine==IMAGE_FILE_MACHINE_I386&&i.sha256=="ec7a6c18f03c6d7463fc3d36b7f663ec23c1477225d46b202b29756ef7554abc"&&i.guid=="d36f6bf3-9aa0-4388-895e-f3e8f776e191"&&i.age==1;}
std::vector<HookRequest> sentinel_hooks_at(std::uintptr_t base) {
    constexpr unsigned char contract[]{0x84,0xc0,0x0f,0x85,0x64,0x05,0,0,
        0x8d,0x4d,0xa4,0xe8,0x87,0xf2,0x01,0,0x84,0xc0,0x0f,0x84,0xd8,0,0,0};
    if (std::memcmp(reinterpret_cast<const void*>(base+0xef79),contract,sizeof(contract)))
        throw std::runtime_error("Reserved property sentinel contract differs");
    return {{"reserved_property_sentinel",0xef79,{contract,contract+8},HookKind::mid_hook,
        reinterpret_cast<void*>(preserve_reserved_value)}};
}
}
