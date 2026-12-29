#include "fixes/features.hpp"
#include <filesystem>
#include <initializer_list>
#include <iostream>
#include <stdexcept>
#include <string>
#include <string_view>

static void check(bool passed, std::string_view message) {
    if (!passed) throw std::runtime_error(std::string(message));
}

namespace fixes = rf::multiplayer_fixes;

static void check_enabled(const rf::Config& config, std::initializer_list<std::string_view> expected,
                          std::string_view profile) {
    for (const auto& feature : fixes::features) {
        const bool required = std::ranges::find(expected, feature.id) != expected.end();
        if (config.enabled(feature.id) != required)
            throw std::runtime_error(std::string(profile) + ": unexpected " + std::string(feature.id));
    }
}

static void check_missing_dependency(std::string_view config, std::string_view message) {
    try {
        fixes::validate_dependencies(rf::parse_config(config));
    } catch (const std::runtime_error& error) {
        check(error.what() == message, error.what());
        return;
    }
    throw std::runtime_error("Missing dependency accepted: " + std::string(message));
}

static void check_profiles(const std::filesystem::path& profiles) {
    const auto off = rf::parse_config("");
    check_enabled(off, {}, "base profile without RoNFixes settings");
    const fixes::FeatureSnapshot disabled(off);
    for (const auto& feature : fixes::features) check(disabled.status(feature.id) == RF_FEATURE_OFF, feature.id);
    check(!fixes::selects_target(off, fixes::FeatureTarget::net) && !fixes::selects_target(off, fixes::FeatureTarget::proxy),
          "Disabled multiplayer features selected native dependencies");

    // Standard profile: every fix and player feature is on; only diagnostic tools stay off.
    // multiplayer_create_pre_submit is supplied by the text_transport bundle.
    const auto standard = rf::load_config(profiles / "RoNFixes.ini");
    fixes::validate_dependencies(standard);
    for (const auto& feature : fixes::features) {
        const bool diagnostic = feature.id == "multiplayer_diagnostics" || feature.id == "multiplayer_create_pre_submit";
        check(standard.enabled(feature.id) != diagnostic, std::string("standard: ") + std::string(feature.id));
    }
    for (const auto* plugin : {"terrain_vertex_growth", "setupwin_save_load", "farther_zoom", "build_shift_click",
                              "build_right_click_cancel", "scale_click_drag_distance", "bark_trireme_damage",
                              "object_mask_damage", "offmap_lookup", "missing_gather_target", "chinese_assimilation",
                              "persian_capitals", "nomad_attrition", "single_collector", "random_start_spread",
                              "capital_move_notice", "recording_shutdown", "sound_path_lifetime", "display_mode_index",
                              "large_woods", "replay_fast_read",
                              "multiplayer_fixes"})
        check(standard.plugins.at(plugin), plugin);
    check(!standard.plugins.at("graphics_device_diagnostics"), "standard: diagnostics plugin off");
    for (const auto* feature : {"multiplayer_mod_acquisition", "mod_observation"})
        check(!standard.enabled(feature), std::string("standard: ") + feature);

    const auto diagnostics = rf::load_config(profiles / "MultiplayerDiagnostics.ini");
    check(diagnostics.plugins.at("multiplayer_fixes"), "Diagnostics profile must load the consumer");
    check_enabled(diagnostics, {"multiplayer_diagnostics", "multiplayer_tick_wrap"}, "multiplayer diagnostics");
    const auto validation = rf::load_config(profiles / "MultiplayerValidation.ini");
    fixes::validate_dependencies(validation);
    check_enabled(validation, {"multiplayer_diagnostics", "multiplayer_tick_wrap", "multiplayer_apply", "multiplayer_member_batch",
                  "multiplayer_member_removed", "multiplayer_context_retention", "multiplayer_lifecycle",
                  "multiplayer_create_error", "multiplayer_session_failure", "multiplayer_owner_guard",
                  "multiplayer_start_attempt"}, "multiplayer validation");

    const auto release = rf::load_config(profiles / "MultiplayerRelease.ini");
    fixes::validate_dependencies(release);
    check(std::ranges::count_if(fixes::features, [&](const auto& feature) { return release.enabled(feature.id); }) == 48
          && release.enabled("multiplayer_text_transport") && release.enabled("game_restart")
          && !release.plugins.at("setupwin_save_load"), "Multiplayer release profile");
}

static void check_statuses() {
    check_missing_dependency("[fixes]\nmultiplayer_lobby_admission=true",
                             "multiplayer_lobby_admission requires multiplayer_lifecycle");
    check_missing_dependency("[fixes]\nmultiplayer_rejoin_guard=true",
                             "multiplayer_rejoin_guard requires multiplayer_lifecycle");
    check_missing_dependency("[fixes]\nmultiplayer_update_completion=true",
                             "multiplayer_update_completion requires multiplayer_lifecycle");

    for (auto standalone : {"true", "false"}) {
        const auto config = rf::parse_config(std::string("[fixes]\n")
            + "multiplayer_search_failure=" + standalone + "\n"
            + "multiplayer_search_recovery=true\n"
            + "multiplayer_event_batch=true\n"
            + "multiplayer_callback_lifetime=true\n");
        fixes::FeatureSnapshot snapshot(config);
        snapshot.apply_bundles();
        const std::uint32_t initial_status = config.enabled("multiplayer_search_failure") ? RF_FEATURE_UNAVAILABLE : RF_FEATURE_OFF;
        check(snapshot.status("multiplayer_search_failure") == initial_status, "An inactive bundle reported support");
        check(snapshot.status("multiplayer_search_recovery") == RF_FEATURE_UNAVAILABLE, "Requested bundle must be installed");
        snapshot.mark_active("multiplayer_search_recovery");
        snapshot.apply_bundles();
        check(snapshot.status("multiplayer_search_recovery") == RF_FEATURE_ACTIVE, "Installed bundle status");
        check(snapshot.status("multiplayer_search_failure") == RF_FEATURE_ACTIVE_VIA_BUNDLE, "Included feature status");
        check(snapshot.status("multiplayer_event_batch") == RF_FEATURE_UNAVAILABLE, "A requirement was reported as included");
        check(snapshot.status("no_such_feature") == RF_FEATURE_UNKNOWN, "Unknown feature status");
    }

    fixes::FeatureSnapshot standalone(rf::parse_config("[fixes]\nmultiplayer_search_failure=true"));
    standalone.mark_active("multiplayer_search_failure");
    standalone.apply_bundles();
    check(standalone.status("multiplayer_search_failure") == RF_FEATURE_ACTIVE, "Installed standalone status");
}

int wmain(int argc, wchar_t** argv) {
    try {
        check(argc == 2, "Pass the checked-in profile directory");
        check_profiles(argv[1]);
        check_statuses();
        std::cout << "RoNFixes profiles and published feature states passed\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
