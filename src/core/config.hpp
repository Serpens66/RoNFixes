#pragma once
#include <filesystem>
#include <map>
#include <string>
#include <string_view>
namespace rf {
struct Config {
    std::map<std::string, bool> fixes{
        {"setupwin_save_load", true},
        {"multiplayer_tick_wrap", true},
        {"farther_zoom", true},
        {"local_mod_startup", false},
        {"local_mod_scripts", false},
        {"additive_mods", false},
        {"bark_trireme_damage", false},
        {"object_mask_damage", false},
        {"multiplayer_lock_order", false},
        {"multiplayer_connection_deadline", false},
        {"multiplayer_ready_slot_guard", false},
        {"multiplayer_capacity", false},
        {"multiplayer_host_roles", false},
        {"multiplayer_join_lifetime", false},
        {"multiplayer_callback_lifetime", false},
        {"multiplayer_rejected_update", false},
        {"multiplayer_rejected_create", false},
        {"multiplayer_rejected_leave", false},
        {"multiplayer_rejected_join", false},
        {"multiplayer_rejected_lock", false},
        {"multiplayer_rejected_kick", false},
        {"multiplayer_rejected_clear_self", false},
        {"multiplayer_rejected_find", false},
        {"multiplayer_search_failure", false},
        {"multiplayer_log_capacity", false},
        {"multiplayer_handle_uniqueness", false},
        {"multiplayer_lobby_admission", false},
        {"multiplayer_text_transport", false},
        {"multiplayer_create_pre_submit", false},
        {"multiplayer_search_recovery", false},
        {"multiplayer_name_slot", false},
        {"multiplayer_invitation_intent", false},
        {"multiplayer_receiver_cache_move", false},
        {"multiplayer_receiver_array", false},
        {"multiplayer_reserved_sentinel", false},
        {"multiplayer_event_batch", false},
        {"multiplayer_pump_counter", false},
        {"multiplayer_departure_identity", false},
        {"multiplayer_cache_session_reset", false},
        {"multiplayer_cache_replay", false},
        {"multiplayer_timeout_identity", false},
        {"multiplayer_endpoint_identity", false},
        {"multiplayer_diagnostics", false},
        {"multiplayer_apply", false},
        {"multiplayer_member_batch", false},
        {"multiplayer_member_removed", false},
        {"multiplayer_context_retention", false},
        {"multiplayer_lifecycle", false},
        {"multiplayer_create_error", false},
        {"multiplayer_session_failure", false},
        {"multiplayer_join_failure", false},
        {"multiplayer_rejoin_guard", false},
        {"multiplayer_owner_guard", false},
        {"multiplayer_start_attempt", false},
        {"multiplayer_update_completion", false},
        {"multiplayer_mod_description", false},
        {"multiplayer_saved_transition", false},
        {"multiplayer_lobby_initialization", false},
    };
    bool enabled(std::string_view id) const;
};
Config parse_config(std::string_view text);
Config load_config(const std::filesystem::path& path);
}
