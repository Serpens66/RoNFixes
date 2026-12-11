#pragma once
#include "game/ee2024/native_guard.hpp"

namespace rf::multiplayer_join_failure {
inline void verify_contract(std::uintptr_t base) {
    verify_native_region(base, 0x10000000, 0x17d30, 664,
                         "076ee6a4eb730d4ee5948f73cb09fa306fd52865f9970de6028b213282ec9c00", {0x6, 0x18, 0x92, 0xff, 0x1a2, 0x1fd, 0x21a, 0x246});
}
}
