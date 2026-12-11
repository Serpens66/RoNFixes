#include "module.hpp"
#include <cstring>
#include <stdexcept>
namespace rf::multiplayer_search_failure {
namespace {
std::uintptr_t failure_return;
void return_after_error(safetyhook::Context& c) noexcept {
    // Error text is destroyed and EH state is -1. Do not fall through to onSuccess.
    c.eip=failure_return;
}
}
bool supported(const BuildIdentity& i) {return i.machine==IMAGE_FILE_MACHINE_I386&&i.sha256=="ec7a6c18f03c6d7463fc3d36b7f663ec23c1477225d46b202b29756ef7554abc"&&i.guid=="d36f6bf3-9aa0-4388-895e-f3e8f776e191"&&i.age==1;}
std::vector<HookRequest> hooks_at(std::uintptr_t b) {
    constexpr unsigned char source[]{0x8b,0xb5,0x50,0xff,0xff,0xff,0x8b,0x46,0x04};
    constexpr unsigned char epilogue[]{0x8b,0x4d,0xf4,0x64,0x89,0x0d,0,0,0,0,0x59,0x5f,0x5e};
    constexpr unsigned char cleanup[]{0xc7,0x45,0xfc,0xff,0xff,0xff,0xff};
    if(std::memcmp(reinterpret_cast<void*>(b+0x15a23),source,sizeof source)||
       std::memcmp(reinterpret_cast<void*>(b+0x15d40),epilogue,sizeof epilogue)||
       std::memcmp(reinterpret_cast<void*>(b+0x159e0),cleanup,sizeof cleanup))
        throw std::runtime_error("Search failure return contract differs");
    failure_return=b+0x15d40;
    return {{"search_failure_return",0x15a23,{source,source+6},HookKind::mid_hook,reinterpret_cast<void*>(return_after_error)}};
}
}
