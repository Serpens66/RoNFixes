#pragma once
#include "core/config.hpp"
#include <RoNFixes/feature_status.h>
#include <algorithm>
#include <array>
#include <stdexcept>
#include <string_view>

namespace rf::multiplayer_fixes {
enum class FeatureTarget { none, proxy, net, sdk };

struct Feature {
    std::string_view id;
    FeatureTarget target = FeatureTarget::none;
    std::array<std::string_view, 8> requires_features{};
    std::array<std::string_view, 2> included_by{};
    bool network_required = true;
};

// A bundle supplies the corresponding feature even when its separate switch is off.
inline constexpr Feature features[]{
    {"multiplayer_apply", FeatureTarget::none, {}, {}, false},
    {"multiplayer_boot_pending", FeatureTarget::none, {}, {}, false},
    {"multiplayer_cache_replay", FeatureTarget::net},
    {"multiplayer_cache_session_reset", FeatureTarget::net, {"multiplayer_cache_replay"}},
    {"multiplayer_callback_lifetime", FeatureTarget::proxy},
    {"multiplayer_capacity", FeatureTarget::net},
    // Required: changes simulation on the order giver's PC (gather points, airbase orders).
    {"multiplayer_city_gather"},
    {"multiplayer_connection_deadline", FeatureTarget::none, {"multiplayer_start_attempt"}},
    {"multiplayer_context_retention", FeatureTarget::proxy},
    {"multiplayer_create_error"},
    {"multiplayer_create_pre_submit", FeatureTarget::proxy, {}, {"multiplayer_text_transport"}},
    {"multiplayer_departure_identity", FeatureTarget::net},
    {"multiplayer_diagnostics", FeatureTarget::proxy, {}, {}, false},
    // Required: every peer must apply the same drop option.
    {"multiplayer_drop_decision"},
    // Required: all peers must follow the same rule for taking over a drop.
    {"multiplayer_drop_quorum"},
    // Required (conservative): changes what this PC resends for a dropped player.
    {"multiplayer_drop_resend"},
    // Required: every peer must drop the player at the same turn.
    {"multiplayer_drop_turn"},
    {"multiplayer_endpoint_identity", FeatureTarget::proxy},
    {"multiplayer_event_batch", FeatureTarget::proxy, {"multiplayer_callback_lifetime"}},
    // Local: only changes what this PC sends; receivers are unchanged.
    {"multiplayer_group_cache", FeatureTarget::none, {}, {}, false},
    {"multiplayer_handle_uniqueness", FeatureTarget::sdk},
    {"multiplayer_host_roles", FeatureTarget::net},
    {"multiplayer_invitation_intent", FeatureTarget::proxy},
    {"multiplayer_join_failure", FeatureTarget::proxy},
    {"multiplayer_join_lifetime", FeatureTarget::net},
    {"multiplayer_lifecycle", FeatureTarget::proxy},
    {"multiplayer_lobby_admission", FeatureTarget::proxy,
        {"multiplayer_lifecycle", "multiplayer_callback_lifetime", "multiplayer_event_batch", "multiplayer_update_completion"}},
    {"multiplayer_lobby_initialization"},
    // Local: only guards missing names and controls in this PC's lobby window.
    {"multiplayer_lobby_window_guard", FeatureTarget::none, {}, {}, false},
    {"multiplayer_lock_order", FeatureTarget::proxy, {"multiplayer_start_attempt"}},
    {"multiplayer_log_capacity", FeatureTarget::net, {}, {}, false},
    // Local: only decides whether this PC's login wait still accepts an error text.
    {"multiplayer_login_wait", FeatureTarget::none, {}, {}, false},
    {"multiplayer_member_batch", FeatureTarget::proxy},
    {"multiplayer_member_removed", FeatureTarget::proxy},
    {"multiplayer_mod_description", FeatureTarget::proxy},
    {"multiplayer_name_slot", FeatureTarget::proxy},
    // Local: only decides when this PC removes itself; no message or simulation change.
    {"multiplayer_offline_check", FeatureTarget::net, {}, {}, false},
    // Required: every peer must choose the same desync recovery donor.
    {"multiplayer_oos_donor"},
    {"multiplayer_owner_guard", FeatureTarget::proxy},
    // Local: only rejects messages whose native handling would corrupt this PC's memory.
    {"multiplayer_package_guard", FeatureTarget::none, {}, {}, false},
    {"multiplayer_pump_counter"},
    {"multiplayer_ready_slot_guard", FeatureTarget::none, {}, {"multiplayer_connection_deadline"}},
    {"multiplayer_receiver_array", FeatureTarget::proxy,
        {}, {"multiplayer_receiver_cache_move", "multiplayer_text_transport"}},
    {"multiplayer_receiver_cache_move", FeatureTarget::proxy, {}, {"multiplayer_text_transport"}},
    {"multiplayer_rejected_clear_self", FeatureTarget::proxy},
    {"multiplayer_rejected_create", FeatureTarget::proxy},
    {"multiplayer_rejected_find", FeatureTarget::proxy},
    {"multiplayer_rejected_join", FeatureTarget::proxy},
    {"multiplayer_rejected_kick", FeatureTarget::proxy},
    {"multiplayer_rejected_leave", FeatureTarget::proxy},
    {"multiplayer_rejected_lock", FeatureTarget::proxy},
    {"multiplayer_rejected_update", FeatureTarget::proxy},
    // Local: only changes how many own broadcasts this PC replays after a rejoin.
    {"multiplayer_rejoin_cache", FeatureTarget::proxy, {}, {}, false},
    // Local: only stops duplicate rejoin attempts of this PC.
    {"multiplayer_rejoin_chain", FeatureTarget::proxy, {}, {}, false},
    {"multiplayer_rejoin_guard", FeatureTarget::proxy, {"multiplayer_lifecycle"}},
    // Required: mixed timeouts let one PC keep a player that another already removed.
    {"multiplayer_rejoin_window", FeatureTarget::net},
    {"multiplayer_reserved_sentinel", FeatureTarget::proxy},
    // Required: changes the sent checksum totals; a mixed setting reports a desync.
    {"multiplayer_rng_checksum"},
    // Local: only what this PC shows for unknown values in the room list.
    {"multiplayer_room_values", FeatureTarget::none, {}, {}, false},
    {"multiplayer_saved_transition", FeatureTarget::proxy},
    // Required: a deterministic script seed changes the simulation of every peer.
    {"multiplayer_script_seed"},
    {"multiplayer_search_failure", FeatureTarget::proxy, {}, {"multiplayer_search_recovery"}},
    {"multiplayer_search_recovery", FeatureTarget::proxy, {"multiplayer_event_batch"}},
    {"multiplayer_session_failure", FeatureTarget::proxy},
    // Local: only delays this PC's own peer check by one call after a local stall.
    {"multiplayer_stall_guard", FeatureTarget::net, {}, {}, false},
    {"multiplayer_start_attempt", FeatureTarget::proxy},
    // Local: the host uses the native cancellation; a guest only catches up with a start the others already made.
    {"multiplayer_start_countdown", FeatureTarget::none, {}, {}, false},
    // Local: only the host's own check of the chosen teams reads this flag.
    {"multiplayer_team_rules", FeatureTarget::none, {}, {}, false},
    {"multiplayer_text_transport", FeatureTarget::proxy,
        {"multiplayer_lobby_admission", "multiplayer_update_completion", "multiplayer_lifecycle",
         "multiplayer_callback_lifetime", "multiplayer_event_batch", "multiplayer_search_recovery",
         "multiplayer_rejected_create", "multiplayer_rejected_update"}},
    {"multiplayer_tick_wrap", FeatureTarget::net},
    {"multiplayer_timeout_identity", FeatureTarget::net},
    {"multiplayer_update_completion", FeatureTarget::proxy, {"multiplayer_lifecycle"}},
    // Local: only this PC's vote timer; decisions are aligned by multiplayer_drop_decision.
    {"multiplayer_vote_timer", FeatureTarget::none, {}, {}, false},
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

inline constexpr auto declared_features = [] {
    std::array<const char*, feature_count + 1> ids{};
    for (std::size_t i = 0; i < feature_count; ++i) ids[i] = features[i].id.data();
    return ids;
}();

inline void validate_dependencies(const Config& config) {
    for (const auto& feature : features) {
        if (!config.enabled(feature.id)) continue;
        for (auto required : feature.requires_features)
            if (!required.empty() && !config.enabled(required))
                throw std::runtime_error(std::string(feature.id) + " requires " + std::string(required));
    }
}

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
