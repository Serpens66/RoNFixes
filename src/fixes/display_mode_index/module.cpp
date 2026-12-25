#include "module.hpp"
#include "../multiplayer_event_log.hpp"

// D3D11Context::change_resolution (d3dgl.dll, RVA 0x1b430) corrects a negative display mode index but not
// one past the end of the list. A saved index can become too large with another monitor or driver, and
// the renderer then builds its swap chain from unrelated memory.
// Reported and first fixed by Soul (soul-builds) in IRoN / RoN-Fix, commit b12f111 (MIT).
namespace rf::display_mode_index {
namespace {
multiplayer_event_log::Budget mode_log{8};

void check_index(safetyhook::Context& context) {
    const auto renderer = context.edi;
    const int count = *reinterpret_cast<const std::int32_t*>(renderer + 0x2d8);
    const auto* modes = *reinterpret_cast<const Mode* const*>(renderer + 0x2e4);
    auto& index = *reinterpret_cast<std::int32_t*>(context.ebp + 8);
    if (count <= 0 || !modes || index < count) return;   // a negative index keeps its native handling
    DEVMODEW desktop{};
    desktop.dmSize = sizeof desktop;
    if (!EnumDisplaySettingsW(nullptr, ENUM_REGISTRY_SETTINGS, &desktop)) desktop.dmPelsWidth = desktop.dmPelsHeight = 0;
    const int chosen = choose({modes, static_cast<std::size_t>(count)}, index,
                              static_cast<int>(desktop.dmPelsWidth), static_cast<int>(desktop.dmPelsHeight));
    multiplayer_event_log::write(mode_log, "display_mode_index", "mode %d of %d does not exist; using %d (%dx%d)",
                                 index, count, chosen, modes[chosen].width, modes[chosen].height);
    index = chosen;
}
}

int choose(std::span<const Mode> modes, int index, int desktop_width, int desktop_height) noexcept {
    if (index >= 0 && static_cast<std::size_t>(index) < modes.size()) return index;
    int best = 0;
    for (int i = 0; i < static_cast<int>(modes.size()); ++i) {
        if (modes[i].width == desktop_width && modes[i].height == desktop_height) return i;
        if (static_cast<std::int64_t>(modes[i].width) * modes[i].height >
            static_cast<std::int64_t>(modes[best].width) * modes[best].height) best = i;
    }
    return best;
}

std::vector<HookRequest> requests() {
    mode_log.reset();
    // mov eax,[ebp+8] / mov [ebp-0xd4],eax with EDI = renderer
    return {{"display_mode_index", 0x1b465, {0x8b, 0x45, 0x08, 0x89, 0x85, 0x2c, 0xff, 0xff, 0xff}, HookKind::mid_hook,
             reinterpret_cast<void*>(check_index)}};
}
}
