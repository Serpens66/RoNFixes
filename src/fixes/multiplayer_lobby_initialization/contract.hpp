#pragma once
#include "game/ee2024/native_guard.hpp"

namespace rf::multiplayer_lobby_initialization {
inline void verify_contract(std::uintptr_t base) {
    verify_native_region(base, 0x400000, 0x642165, 36,
                         "95c515ba0cccf9aecc7e3ce401fc72cf7b4fc505ddbbe539b39b952d27e90cba");
    verify_native_region(base, 0x400000, 0x641d20, 165,
                         "d39b274cc408f43954210d0f8a2ced5812ae3a5c9dd4ec53056e58ba01ec6a1e");
}
}
