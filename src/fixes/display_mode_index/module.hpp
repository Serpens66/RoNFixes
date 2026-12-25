#pragma once
#include "core/module.hpp"
#include <cstdint>
#include <span>

namespace rf::display_mode_index {
struct Mode { std::int32_t width, height; std::uint32_t other[10]; };   // d3dgl.dll list entry, 0x30 bytes
static_assert(sizeof(Mode) == 0x30);
int choose(std::span<const Mode> modes, int index, int desktop_width, int desktop_height) noexcept;
std::vector<HookRequest> requests();
}
