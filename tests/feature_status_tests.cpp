#include "core/features.hpp"
#include <filesystem>
#include <initializer_list>
#include <iostream>
#include <stdexcept>
#include <string>
#include <string_view>

static void check(bool passed, std::string_view message) {
    if (!passed) throw std::runtime_error(std::string(message));
}

static void check_enabled(const rf::Config& config, std::initializer_list<std::string_view> expected,
                          std::string_view profile) {
    for (const auto& [id, enabled] : config.fixes) {
        const bool required = std::ranges::find(expected, id) != expected.end();
        if (enabled != required) throw std::runtime_error(std::string(profile) + ": unexpected " + id);
    }
    for (auto id : expected) check(config.enabled(id), id);
}

static void check_missing_dependency(std::string_view config, std::string_view message) {
    try {
        rf::parse_config(config);
    } catch (const std::runtime_error& error) {
        check(error.what() == message, error.what());
        return;
    }
    throw std::runtime_error("Missing dependency accepted: " + std::string(message));
}

static void check_profiles(const std::filesystem::path& profiles) {
    const auto neutral = rf::parse_config("[plugins]\nexample=true\n[host]\nfix_defaults=false\n");
    check_enabled(neutral, {}, "neutral plugin host");
    check_enabled(rf::load_config(profiles / "Modding.ini"), {}, "shipped neutral profile");
    check(neutral.plugins.at("example"), "Neutral host dropped a selected plugin");
    check_enabled(rf::parse_config("[fixes]\nmod_observation=true\n[host]\nfix_defaults=false\n"),
                  {"mod_observation"}, "neutral host with explicit observation");
    check_missing_dependency("[host]\nfix_defaults=false\n[fixes]\nmultiplayer_rejoin_guard=true",
                             "multiplayer_rejoin_guard requires multiplayer_lifecycle");
    check_enabled(rf::parse_config(""), {"setupwin_save_load", "multiplayer_tick_wrap", "farther_zoom",
                  "game_restart", "build_shift_click", "build_right_click_cancel",
                  "scale_click_drag_distance"}, "empty legacy profile");
    check_enabled(rf::parse_config("[fixes]\nsetupwin_save_load=false\n"),
                  {"multiplayer_tick_wrap", "farther_zoom", "game_restart", "build_shift_click",
                   "build_right_click_cancel", "scale_click_drag_distance"}, "partial legacy profile");
    check_enabled(rf::load_config(profiles / "RoNFixes.ini"), {"setupwin_save_load", "multiplayer_tick_wrap",
                  "farther_zoom", "local_mod_startup", "local_mod_scripts", "game_restart",
                  "build_shift_click", "build_right_click_cancel", "scale_click_drag_distance",
                  "multiplayer_fingerprint"}, "standard");
    const auto off = rf::load_config(profiles / "AllesAus.ini");
    check_enabled(off, {}, "all-off");
    const rf::FeatureSnapshot disabled(off);
    for (const auto& feature : rf::features) check(disabled.status(feature.id) == RF_FEATURE_OFF, feature.id);
    check(!rf::selects_target(off, rf::FeatureTarget::net) && !rf::selects_target(off, rf::FeatureTarget::proxy),
          "All-off profile selected native dependencies");

    check_enabled(rf::load_config(profiles / "MultiplayerDiagnostics.ini"),
                  {"multiplayer_diagnostics", "multiplayer_tick_wrap", "farther_zoom", "game_restart"},
                  "multiplayer diagnostics");
    check_enabled(rf::load_config(profiles / "MultiplayerValidation.ini"),
                  {"multiplayer_diagnostics", "multiplayer_tick_wrap", "farther_zoom", "game_restart",
                   "multiplayer_apply", "multiplayer_member_batch", "multiplayer_member_removed",
                   "multiplayer_context_retention", "multiplayer_lifecycle", "multiplayer_create_error",
                   "multiplayer_session_failure", "multiplayer_owner_guard", "multiplayer_start_attempt"},
                  "multiplayer validation");
    const auto release = rf::load_config(profiles / "MultiplayerRelease.ini");
    check(std::ranges::count_if(release.fixes, [](const auto& entry) { return entry.second; }) == 50
          && release.enabled("multiplayer_text_transport") && release.enabled("game_restart")
          && !release.enabled("setupwin_save_load"), "Multiplayer release profile");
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
        rf::FeatureSnapshot snapshot(config);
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

    rf::FeatureSnapshot standalone(rf::parse_config("[fixes]\nmultiplayer_search_failure=true"));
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
