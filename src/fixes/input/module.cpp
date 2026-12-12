#include "module.hpp"
#include "core/platform.hpp"
#include <algorithm>
#include <limits>

namespace rf::input {
namespace {
constexpr std::uintptr_t options_global = 0x806204;
constexpr std::uintptr_t profile_preferences = 0xacd064;
constexpr std::uintptr_t graphsys_global = 0xa335a0;
#ifdef RONFIXES_TESTING
std::uintptr_t test_base;
bool test_shift_down;
bool test_audited_graphics;
#endif

template<class T>
T& field(std::uintptr_t address, std::ptrdiff_t offset) noexcept {
    return *reinterpret_cast<T*>(address + offset);
}

std::uintptr_t game_base() noexcept {
#ifdef RONFIXES_TESTING
    if (test_base) return test_base;
#endif
    static const auto base = reinterpret_cast<std::uintptr_t>(GetModuleHandleW(nullptr));
    return base;
}

bool placing_building() noexcept {
    const auto options = field<std::uintptr_t>(game_base(), options_global);
    // OPTION_BUILD, OPTION_BUILD_MILITARY and OPTION_BUILD_WONDER.
    return options && field<int>(options, 0x24) == 1 &&
        field<unsigned>(options, 0x7c) <= 2 && field<int>(options, 0xb0) >= 0;
}

bool shift_down() noexcept {
#ifdef RONFIXES_TESTING
    if (test_base) return test_shift_down;
#endif
    return GetKeyState(VK_SHIFT) < 0;
}

void preserve_shift_build_click(safetyhook::Context& context) {
    // At this point EBX is the Console and the native mouse-up gates have run.
    auto& suppress_click = field<int>(context.ebx, 0x2f4);
    if (suppress_click && field<unsigned>(context.ebx, 0x2dc) == 1 &&
        placing_building() && shift_down()) {
        suppress_click = 0;
    }
}

void prefer_build_cancel(safetyhook::Context& context) {
    // EDI is the Console. The displaced conversion and original right_click
    // still handle the release and the native drag-state cleanup.
    auto& clicking = field<int>(context.edi, 0x2f0);
    constexpr unsigned right_click_executes = 0x20;
    if (!clicking && !(field<unsigned>(game_base(), profile_preferences) & right_click_executes)
        && placing_building()) {
        clicking = 1;
    }
}

bool uses_audited_graphics() noexcept {
#ifdef RONFIXES_TESTING
    if (test_base) return test_audited_graphics;
#endif
    // d3dgl is loaded by the game after bootstrap and stays loaded for the
    // game process. Check it once before interpreting its GraphSys fields.
    static const bool verified = [] {
        const auto graphics = GetModuleHandleW(L"d3dgl.dll");
        if (!graphics) return false;
        try {
            return is_ee2024_graphics(inspect_binary(module_path(graphics)));
        } catch (...) {
            return false;
        }
    }();
    return verified;
}

void scale_drag_distance(safetyhook::Context& context) {
    auto& threshold = field<int>(context.ebp, -0x24);
    const auto graphics = field<std::uintptr_t>(game_base(), graphsys_global);
    if (!graphics || threshold <= 0 || !uses_audited_graphics()) return;
    const auto height = field<int>(graphics, 0x364);
    if (height <= 0 || field<float>(graphics, 0x350) != 1.0f ||
        field<float>(graphics, 0x354) != 1.0f) return;

    constexpr int reference_height = 1080;
    const auto scaled = (static_cast<std::int64_t>(threshold) * height + reference_height / 2)
        / reference_height;
    threshold = static_cast<int>(std::clamp<std::int64_t>(scaled, 1, (std::numeric_limits<int>::max)()));
}
}

#ifdef RONFIXES_TESTING
void bind_test_input(std::uintptr_t base, bool shift_down, bool audited_graphics) noexcept {
    test_base = base;
    test_shift_down = shift_down;
    test_audited_graphics = audited_graphics;
}
#endif

ModuleCheck check(const BuildIdentity& identity) {
    return is_ee2024(identity) ? ModuleCheck{Status::ok, "Audited game map mouse input"}
                              : ModuleCheck{Status::unsupported_build, "Unsupported input build"};
}

std::vector<HookRequest> shift_click_hooks(const BuildIdentity&) {
    return {{"preserve_shift_build_click", 0x3cdf8c, {0x83,0xbb,0xf4,0x02,0,0,0},
             HookKind::mid_hook, reinterpret_cast<void*>(preserve_shift_build_click)}};
}

std::vector<HookRequest> right_click_hooks(const BuildIdentity&) {
    return {{"prefer_build_cancel", 0x3cd590, {0xe8,0xab,0x72,0x0a,0},
             HookKind::mid_hook, reinterpret_cast<void*>(prefer_build_cancel)}};
}

std::vector<HookRequest> drag_distance_hooks(const BuildIdentity&) {
    return {{"scale_drag_distance", 0x3cf184, {0x8b,0x4d,0xd8,0x3b,0x45,0xdc},
             HookKind::mid_hook, reinterpret_cast<void*>(scale_drag_distance)}};
}
}
