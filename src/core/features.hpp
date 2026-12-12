#pragma once
#include "config.hpp"
#include <RoNFixes/feature_status.h>
#include <algorithm>
#include <array>
#include <stdexcept>
#include <string_view>

namespace rf {
enum class FeatureTarget { none, proxy, net, sdk };

struct Feature {
    std::string_view id;
    bool enabled_by_default;
    FeatureTarget target = FeatureTarget::none;
    std::array<std::string_view, 8> requires_features{};
    std::array<std::string_view, 2> included_by{};
};

// IDs are also the public INI keys. A bundle replaces the corresponding
// standalone hook plan even when both switches are enabled.
inline constexpr Feature features[]{
    {"additive_mods", false},
    {"bark_trireme_damage", false},
    {"build_right_click_cancel", true},
    {"build_shift_click", true},
    {"farther_zoom", true},
    {"game_restart", true},
    {"graphics_device_diagnostics", false},
    {"local_mod_scripts", false},
    {"local_mod_startup", false},
    {"mod_observation", false},
    {"multiplayer_apply", false},
    {"multiplayer_cache_replay", false, FeatureTarget::net},
    {"multiplayer_cache_session_reset", false, FeatureTarget::net, {"multiplayer_cache_replay"}},
    {"multiplayer_callback_lifetime", false, FeatureTarget::proxy},
    {"multiplayer_capacity", false, FeatureTarget::net},
    {"multiplayer_connection_deadline", false, FeatureTarget::none, {"multiplayer_start_attempt"}},
    {"multiplayer_context_retention", false, FeatureTarget::proxy},
    {"multiplayer_create_error", false},
    {"multiplayer_create_pre_submit", false, FeatureTarget::proxy, {}, {"multiplayer_text_transport"}},
    {"multiplayer_departure_identity", false, FeatureTarget::net},
    {"multiplayer_diagnostics", false, FeatureTarget::proxy},
    {"multiplayer_endpoint_identity", false, FeatureTarget::proxy},
    {"multiplayer_event_batch", false, FeatureTarget::proxy, {"multiplayer_callback_lifetime"}},
    {"multiplayer_fingerprint", false, FeatureTarget::proxy},
    {"multiplayer_handle_uniqueness", false, FeatureTarget::sdk},
    {"multiplayer_host_roles", false, FeatureTarget::net},
    {"multiplayer_invitation_intent", false, FeatureTarget::proxy},
    {"multiplayer_join_failure", false, FeatureTarget::proxy},
    {"multiplayer_join_lifetime", false, FeatureTarget::net},
    {"multiplayer_lifecycle", false, FeatureTarget::proxy},
    {"multiplayer_lobby_admission", false, FeatureTarget::proxy,
        {"multiplayer_lifecycle", "multiplayer_callback_lifetime", "multiplayer_event_batch", "multiplayer_update_completion"}},
    {"multiplayer_lobby_initialization", false},
    {"multiplayer_lock_order", false, FeatureTarget::proxy, {"multiplayer_start_attempt"}},
    {"multiplayer_log_capacity", false, FeatureTarget::net},
    {"multiplayer_member_batch", false, FeatureTarget::proxy},
    {"multiplayer_member_removed", false, FeatureTarget::proxy},
    {"multiplayer_mod_acquisition", false},
    {"multiplayer_mod_description", false, FeatureTarget::proxy},
    {"multiplayer_name_slot", false, FeatureTarget::proxy},
    {"multiplayer_owner_guard", false, FeatureTarget::proxy},
    {"multiplayer_pump_counter", false},
    {"multiplayer_ready_slot_guard", false, FeatureTarget::none, {}, {"multiplayer_connection_deadline"}},
    {"multiplayer_receiver_array", false, FeatureTarget::proxy,
        {}, {"multiplayer_receiver_cache_move", "multiplayer_text_transport"}},
    {"multiplayer_receiver_cache_move", false, FeatureTarget::proxy, {}, {"multiplayer_text_transport"}},
    {"multiplayer_rejected_clear_self", false, FeatureTarget::proxy},
    {"multiplayer_rejected_create", false, FeatureTarget::proxy},
    {"multiplayer_rejected_find", false, FeatureTarget::proxy},
    {"multiplayer_rejected_join", false, FeatureTarget::proxy},
    {"multiplayer_rejected_kick", false, FeatureTarget::proxy},
    {"multiplayer_rejected_leave", false, FeatureTarget::proxy},
    {"multiplayer_rejected_lock", false, FeatureTarget::proxy},
    {"multiplayer_rejected_update", false, FeatureTarget::proxy},
    {"multiplayer_rejoin_guard", false, FeatureTarget::proxy, {"multiplayer_lifecycle"}},
    {"multiplayer_reserved_sentinel", false, FeatureTarget::proxy},
    {"multiplayer_saved_transition", false, FeatureTarget::proxy},
    {"multiplayer_search_failure", false, FeatureTarget::proxy, {}, {"multiplayer_search_recovery"}},
    {"multiplayer_search_recovery", false, FeatureTarget::proxy, {"multiplayer_event_batch"}},
    {"multiplayer_session_failure", false, FeatureTarget::proxy},
    {"multiplayer_start_attempt", false, FeatureTarget::proxy},
    {"multiplayer_text_transport", false, FeatureTarget::proxy,
        {"multiplayer_lobby_admission", "multiplayer_update_completion", "multiplayer_lifecycle",
         "multiplayer_callback_lifetime", "multiplayer_event_batch", "multiplayer_search_recovery",
         "multiplayer_rejected_create", "multiplayer_rejected_update"}},
    {"multiplayer_tick_wrap", true, FeatureTarget::net},
    {"multiplayer_timeout_identity", false, FeatureTarget::net},
    {"multiplayer_update_completion", false, FeatureTarget::proxy, {"multiplayer_lifecycle"}},
    {"object_mask_damage", false},
    {"scale_click_drag_distance", true},
    {"setupwin_save_load", true},
    {"terrain_vertex_growth", false},
};

inline constexpr std::size_t feature_count = std::size(features);

inline constexpr std::size_t feature_index(std::string_view id) noexcept {
    const auto* entry = std::ranges::lower_bound(features, id, {}, &Feature::id);
    return entry != std::end(features) && entry->id == id
        ? static_cast<std::size_t>(entry - features) : feature_count;
}

inline constexpr bool valid_feature_id(std::string_view id) noexcept {
    return !id.empty() && id.size() <= RONFIXES_FEATURE_ID_MAX_BYTES &&
        std::ranges::all_of(id, [](char c) {
            return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_';
        });
}

inline constexpr std::string_view fix_plugin(std::string_view id) noexcept {
    if (id.starts_with("multiplayer_")) return "multiplayer_fixes";
    if (id == "mod_observation" || id == "additive_mods") return "mod_content";
    return id;
}

inline constexpr bool is_fix_plugin(std::string_view id) noexcept {
    return id == "multiplayer_fixes" || id == "mod_content" ||
        (feature_index(id) != feature_count && fix_plugin(id) == id);
}

static_assert([] {
    for (std::size_t i = 0; i < feature_count; ++i) {
        const auto& feature = features[i];
        if (!valid_feature_id(feature.id) || feature_index(feature.id) != i) return false;
        for (auto requirement : feature.requires_features)
            if (!requirement.empty() && (requirement == feature.id || feature_index(requirement) == feature_count)) return false;
        for (auto bundle : feature.included_by)
            if (!bundle.empty() && (bundle == feature.id || feature_index(bundle) == feature_count)) return false;
    }
    return true;
}(), "Feature IDs must be unique, sorted and refer to known features");

inline bool selects_target(const Config& config, FeatureTarget target) {
    return std::ranges::any_of(features, [&](const Feature& feature) {
        return feature.target == target && config.enabled(feature.id);
    });
}

class FeatureSnapshot {
    std::array<std::uint32_t, feature_count> states_{};
public:
    constexpr FeatureSnapshot() = default;
    explicit FeatureSnapshot(const Config& config) {
        for (std::size_t i = 0; i < feature_count; ++i)
            states_[i] = config.enabled(features[i].id) ? RF_FEATURE_UNAVAILABLE : RF_FEATURE_OFF;
    }

    void mark_active(std::string_view id) {
        const auto index = feature_index(id);
        if (index == feature_count || states_[index] == RF_FEATURE_OFF)
            throw std::logic_error("Unexpected active feature: " + std::string(id));
        states_[index] = RF_FEATURE_ACTIVE;
    }

    void apply_bundles() {
        for (std::size_t i = 0; i < feature_count; ++i) {
            for (auto bundle : features[i].included_by) {
                if (!bundle.empty() && states_[feature_index(bundle)] == RF_FEATURE_ACTIVE) {
                    states_[i] = RF_FEATURE_ACTIVE_VIA_BUNDLE;
                    break;
                }
            }
        }
    }

    std::uint32_t status(std::string_view id) const noexcept {
        const auto index = feature_index(id);
        return index == feature_count ? RF_FEATURE_UNKNOWN : states_[index];
    }
};
}
