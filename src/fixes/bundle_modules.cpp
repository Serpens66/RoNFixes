#include "core/module.hpp"
#include "fixes/farther_zoom/module.hpp"
#include "fixes/input/module.hpp"
#include "fixes/terrain_vertex_growth/module.hpp"
#include "fixes/multiplayer_lobby_initialization/module.hpp"
#include "fixes/multiplayer_pump_counter/module.hpp"
#include <array>

namespace rf {
namespace save_load {
ModuleCheck check(const BuildIdentity& identity);
std::vector<HookRequest> hooks(const BuildIdentity& identity);
}
namespace multiplayer_diagnostics {
ModuleCheck check(const BuildIdentity& identity);
std::vector<HookRequest> hooks(const BuildIdentity& identity);
}
namespace bark_trireme_damage {
ModuleCheck check(const BuildIdentity& identity);
std::vector<HookRequest> hooks(const BuildIdentity& identity);
}
namespace object_mask_damage {
ModuleCheck check(const BuildIdentity& identity);
std::vector<HookRequest> hooks(const BuildIdentity& identity);
}
namespace local_mod_scripts {
ModuleCheck check(const BuildIdentity& identity);
std::vector<HookRequest> hooks(const BuildIdentity& identity);
}
namespace local_mod_startup {
ModuleCheck check(const BuildIdentity& identity);
std::vector<HookRequest> hooks(const BuildIdentity& identity);
}
namespace mod_observation {
ModuleCheck check(const BuildIdentity& identity);
std::vector<HookRequest> hooks(const BuildIdentity& identity);
}
namespace additive_mods {
ModuleCheck check(const BuildIdentity& identity);
std::vector<HookRequest> hooks(const BuildIdentity& identity);
}
namespace multiplayer_apply {
ModuleCheck check(const BuildIdentity& identity);
std::vector<HookRequest> hooks(const BuildIdentity& identity);
}
namespace multiplayer_mod_acquisition {
ModuleCheck check(const BuildIdentity& identity);
std::vector<HookRequest> hooks(const BuildIdentity& identity);
}
namespace multiplayer_mod_description {
ModuleCheck check(const BuildIdentity& identity);
std::vector<HookRequest> hooks(const BuildIdentity& identity);
}

std::span<const FixModule> registered_modules() {
    static constexpr std::array modules{
        FixModule{"setupwin_save_load", "Early native multiplayer save participant check",
                  save_load::check, save_load::hooks},
        FixModule{"multiplayer_diagnostics", "Host lobby creation diagnostics",
                  multiplayer_diagnostics::check, multiplayer_diagnostics::hooks},
        FixModule{"multiplayer_pump_counter", "Restore network pump recursion depth after exceptions",
                  multiplayer_pump_counter::check, multiplayer_pump_counter::hooks},
        FixModule{"multiplayer_apply", "Preserve Apply while local changes remain",
                  multiplayer_apply::check, multiplayer_apply::hooks},
        FixModule{"multiplayer_mod_acquisition", "Reject unavailable multiplayer Workshop game mods",
                  multiplayer_mod_acquisition::check, multiplayer_mod_acquisition::hooks},
        FixModule{"multiplayer_mod_description", "Correct mod and scenario description receive capacity",
                  multiplayer_mod_description::check, multiplayer_mod_description::hooks},
        FixModule{"multiplayer_lobby_initialization", "Initialize lobby update state",
                  multiplayer_lobby_initialization::check, multiplayer_lobby_initialization::hooks},
        FixModule{"local_mod_startup", "Apply saved local mod state before loading startup assets",
                  local_mod_startup::check, local_mod_startup::hooks},
        FixModule{"local_mod_scripts", "Preserve the selected local package in Solo script paths",
                  local_mod_scripts::check, local_mod_scripts::hooks},
        FixModule{"mod_observation", "Observe game contexts, confirmed mod files and save/replay activity",
                  mod_observation::check, mod_observation::hooks},
        FixModule{"additive_mods", "Merge rule fragments and show Workshop mod details for Solo",
                  additive_mods::check, additive_mods::hooks},
        FixModule{"bark_trireme_damage", "Preserve the Bark and Trireme age during startup asset reload",
                  bark_trireme_damage::check, bark_trireme_damage::hooks},
        FixModule{"object_mask_damage", "Restore the object mask balance key separator",
                  object_mask_damage::check, object_mask_damage::hooks},
        FixModule{"build_shift_click", "Preserve rapid Shift clicks in building placement",
                  input::check, input::shift_click_hooks},
        FixModule{"build_right_click_cancel", "Cancel building placement on a right-button release",
                  input::check, input::right_click_hooks},
        FixModule{"scale_click_drag_distance", "Scale map click and drag thresholds by view height",
                  input::check, input::drag_distance_hooks},
        FixModule{"farther_zoom", "Allow the existing farther camera step",
                  farther_zoom::check, farther_zoom::hooks},
        FixModule{"terrain_vertex_growth", "Preserve terrain resources when buffer growth fails",
                  terrain_vertex_growth::check, terrain_vertex_growth::hooks},
    };
    return modules;
}
}
