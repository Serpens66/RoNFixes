#include "fixes/plugin_support.hpp"
#include "fixes/features.hpp"
#include "core/module.hpp"
#include "core/platform.hpp"
#include <algorithm>
#include <array>
#include <memory>
#include <utility>
#include "fixes/multiplayer_text_codec/create_entry.hpp"
#include "fixes/multiplayer_handle_uniqueness/module.hpp"
#include "fixes/multiplayer_search_recovery/module.hpp"
#include "fixes/multiplayer_name_slot/module.hpp"
#include "fixes/multiplayer_invitation_completion/native_intent.hpp"
#include "fixes/multiplayer_search_failure/module.hpp"
#include "fixes/multiplayer_text_codec/receiver_hooks.hpp"
#include "fixes/multiplayer_text_codec/receive_routing.hpp"
#include "fixes/multiplayer_text_codec/sender_hooks.hpp"
#include "fixes/multiplayer_text_codec/cache_protocol_hooks.hpp"
#include "fixes/multiplayer_text_codec/dto_unicode_hooks.hpp"
#include "fixes/multiplayer_text_codec/update_entry.hpp"

#include "fixes/multiplayer_callback_lifetime/rejected_find.hpp"
#include "fixes/multiplayer_callback_lifetime/rejected_clear_self.hpp"
#include "fixes/multiplayer_callback_lifetime/rejected_kick.hpp"
#include "fixes/multiplayer_callback_lifetime/rejected_lock.hpp"
#include "fixes/multiplayer_callback_lifetime/rejected_join.hpp"
#include "fixes/multiplayer_callback_lifetime/rejected_leave.hpp"
#include "fixes/multiplayer_callback_lifetime/rejected_create.hpp"
#include "fixes/multiplayer_callback_lifetime/rejected_update.hpp"
#include "fixes/multiplayer_text_codec/sentinel.hpp"
#include "fixes/multiplayer_callback_lifetime/module.hpp"
#include "fixes/multiplayer_event_batch/module.hpp"
#include "fixes/multiplayer_host_roles/module.hpp"
#include "fixes/multiplayer_join_lifetime/module.hpp"
#include "fixes/multiplayer_log_capacity/module.hpp"
#include "fixes/multiplayer_join_failure/module.hpp"
#include "fixes/multiplayer_mod_description/routing.hpp"
#include "fixes/multiplayer_lobby_initialization/module.hpp"
#include "fixes/multiplayer_boot_pending/module.hpp"
#include "fixes/multiplayer_lobby_window_guard/module.hpp"
#include "fixes/multiplayer_team_rules/module.hpp"
#include "fixes/multiplayer_package_guard/module.hpp"
#include "fixes/multiplayer_login_wait/module.hpp"
#include "fixes/multiplayer_drop_turn/module.hpp"
#include "fixes/multiplayer_room_values/module.hpp"
#include "fixes/multiplayer_start_countdown/module.hpp"
#include "fixes/multiplayer_pump_counter/module.hpp"
#include "fixes/multiplayer_oos_donor/module.hpp"
#include "fixes/multiplayer_group_cache/module.hpp"
#include "fixes/multiplayer_drop_consensus/module.hpp"
#include "fixes/multiplayer_city_gather/module.hpp"
#include "fixes/multiplayer_drop_resend/module.hpp"
#include "fixes/multiplayer_vote_timer/module.hpp"
#include "fixes/multiplayer_script_seed/module.hpp"
#include "fixes/multiplayer_rng_checksum/module.hpp"
#include "fixes/multiplayer_rejoin_chain/module.hpp"
#include "fixes/multiplayer_stall_guard/module.hpp"
#include "fixes/multiplayer_capacity/module.hpp"
#include "fixes/multiplayer_ready_slot_guard/module.hpp"
#include "fixes/multiplayer_connection_deadline/module.hpp"
#include "fixes/multiplayer_departure_identity/module.hpp"
#include "fixes/multiplayer_timeout_identity/module.hpp"
#include "fixes/multiplayer_tick_wrap/module.hpp"
#include "fixes/multiplayer_offline_check/module.hpp"
#include "fixes/multiplayer_rejoin_window/module.hpp"
#include "fixes/multiplayer_cache_replay/module.hpp"
#include "fixes/multiplayer_cache_session_reset/module.hpp"
#include "fixes/multiplayer_endpoint_identity/module.hpp"
#include "fixes/multiplayer_lock_order/module.hpp"
#include "fixes/multiplayer_rejoin_guard/binding.hpp"
#include "fixes/multiplayer_creation_attempt/bundle.hpp"
#include "fixes/multiplayer_creation_attempt/native.hpp"
#include "fixes/multiplayer_creation_attempt/thread_bound.hpp"
#include "fixes/multiplayer_start_attempt/native.hpp"
#include "fixes/multiplayer_update_completion/binding.hpp"
#include "fixes/multiplayer_lobby_admission/binding.hpp"
#include "fixes/multiplayer_lobby_admission/composition.hpp"

namespace rf::multiplayer_diagnostics { bool is_proxy(const BuildIdentity&); std::vector<HookRequest> proxy_hooks(); std::vector<HookRequest> chat_proxy_hooks(); }

namespace rf::multiplayer_member_batch { std::vector<HookRequest> hooks_at(std::uintptr_t); }
namespace rf::multiplayer_create_error { std::vector<HookRequest> hooks_at(std::uintptr_t,safetyhook::MidHookFn); }
namespace rf::multiplayer_member_removed { std::vector<HookRequest> hooks_at(std::uintptr_t); }
namespace rf::multiplayer_owner_guard { std::vector<HookRequest> hooks_at(std::uintptr_t); }
namespace rf::multiplayer_saved_transition { std::vector<HookRequest> hooks_at(std::uintptr_t); }
namespace rf::multiplayer_session_failure { std::vector<HookRequest> hooks_at(std::uintptr_t); }
namespace rf::multiplayer_context_retention { std::vector<HookRequest> hooks_at(std::uintptr_t); }

namespace rf::multiplayer_diagnostics {
ModuleCheck check(const BuildIdentity&);
std::vector<HookRequest> hooks(const BuildIdentity&);
}
namespace rf::multiplayer_apply {
ModuleCheck check(const BuildIdentity&);
std::vector<HookRequest> hooks(const BuildIdentity&);
}
namespace rf::multiplayer_mod_description {
ModuleCheck check(const BuildIdentity&);
std::vector<HookRequest> hooks(const BuildIdentity&);
}

namespace rf::multiplayer_fixes {
namespace {
constexpr std::array game_modules{
    FixModule{"multiplayer_diagnostics", "Host lobby creation diagnostics",
              multiplayer_diagnostics::check, multiplayer_diagnostics::hooks},
    FixModule{"multiplayer_pump_counter", "Restore network pump recursion depth after exceptions",
              multiplayer_pump_counter::check, multiplayer_pump_counter::hooks},
    FixModule{"multiplayer_oos_donor", "Select the desync recovery donor among present players",
              multiplayer_oos_donor::check, multiplayer_oos_donor::hooks},
    FixModule{"multiplayer_group_cache", "Keep the sent group cache when add_group adds nothing",
              multiplayer_group_cache::check, multiplayer_group_cache::hooks},
    FixModule{"multiplayer_drop_decision", "Apply one deterministic drop option on all peers",
              multiplayer_drop_consensus::check, multiplayer_drop_consensus::decision_hooks},
    FixModule{"multiplayer_drop_quorum", "Take over a drop reported by at least half of the other players",
              multiplayer_drop_consensus::check, multiplayer_drop_consensus::quorum_hooks},
    FixModule{"multiplayer_city_gather", "Keep city gather feedback free of local simulation changes",
              multiplayer_city_gather::check, multiplayer_city_gather::hooks},
    FixModule{"multiplayer_drop_resend", "Resend dropped players' packages with their original payload",
              multiplayer_drop_resend::check, multiplayer_drop_resend::hooks},
    FixModule{"multiplayer_vote_timer", "Wrap-safe drop vote timeout",
              multiplayer_vote_timer::check, multiplayer_vote_timer::hooks},
    FixModule{"multiplayer_script_seed", "Deterministic script rand_seed in multiplayer",
              multiplayer_script_seed::check, multiplayer_script_seed::hooks},
    FixModule{"multiplayer_rng_checksum", "Include the simulation RNG in the turn checksum",
              multiplayer_rng_checksum::check, multiplayer_rng_checksum::hooks},
    FixModule{"multiplayer_apply", "Preserve Apply while local changes remain",
              multiplayer_apply::check, multiplayer_apply::hooks},
    FixModule{"multiplayer_mod_description", "Correct mod and scenario description receive capacity",
              multiplayer_mod_description::check, multiplayer_mod_description::hooks},
    FixModule{"multiplayer_boot_pending", "Evaluate a boot despite unapplied changes",
        rf::multiplayer_boot_pending::check, rf::multiplayer_boot_pending::hooks},
    FixModule{"multiplayer_lobby_window_guard", "Handle missing names and controls in the lobby window",
        rf::multiplayer_lobby_window_guard::check, rf::multiplayer_lobby_window_guard::hooks},
    FixModule{"multiplayer_team_rules", "Initialize the ranked-game flag of the lobby window",
        rf::multiplayer_team_rules::check, rf::multiplayer_team_rules::hooks},
    FixModule{"multiplayer_package_guard", "Reject malformed command packages and drop votes",
        rf::multiplayer_package_guard::check, rf::multiplayer_package_guard::hooks},
    FixModule{"multiplayer_login_wait", "Ignore late login errors and unrequested Steam login tickets",
        rf::multiplayer_login_wait::check, rf::multiplayer_login_wait::hooks},
    FixModule{"multiplayer_drop_turn", "Drop a player at the same turn on every PC",
        rf::multiplayer_drop_turn::check, rf::multiplayer_drop_turn::hooks},
    FixModule{"multiplayer_room_values", "Ignore unknown map and category numbers of online rooms",
        rf::multiplayer_room_values::check, rf::multiplayer_room_values::hooks},
    FixModule{"multiplayer_start_countdown", "Stop the start countdown when a player leaves",
        rf::multiplayer_start_countdown::check, rf::multiplayer_start_countdown::hooks},
    FixModule{"multiplayer_lobby_initialization", "Initialize lobby update state",
              multiplayer_lobby_initialization::check, multiplayer_lobby_initialization::hooks},
};

void append_hooks(std::vector<rf::HookRequest>& batch, std::string_view owner,
                  std::vector<rf::HookRequest> requests, FeatureSnapshot& snapshot) {
    if (requests.empty()) return;
    snapshot.mark_active(owner);
    for (auto& request : requests) {
        if (request.feature_id.empty()) request.feature_id = owner;
        batch.push_back(std::move(request));
    }
}
struct LifecycleBinding {
    std::unique_ptr<rf::multiplayer_creation_attempt::ThreadBoundObserver> observer;
    ~LifecycleBinding() { if(observer) rf::multiplayer_creation_attempt::set_observer(nullptr); }
};

// Several multiplayer options share the same callbacks and native state. Keep
// their composition inside one plugin, then submit only the final hook plans.
struct Prepared {
    Config config;
    FeatureSnapshot snapshot;
    multiplayer_lobby_admission::Binding admission;
    LifecycleBinding lifecycle;
    multiplayer_rejoin_guard::Binding rejoin;
    multiplayer_update_completion::Binding updates;

    explicit Prepared(Config profile) : config(std::move(profile)), snapshot(config) {}
    Status prepare(const RoNFixesPluginHostV1& plugin_host, const BuildIdentity& identity, Log& log);
    void log_active(Log& log) const;
};

Status Prepared::prepare(const RoNFixesPluginHostV1& plugin_host, const BuildIdentity& identity, Log& log) {
    HMODULE host = GetModuleHandleW(nullptr);
    const auto image_name = std::filesystem::path(plugin_host.game_exe).filename();
    std::vector<HookRequest> game_requests, proxy_requests, net_requests, sdk_requests;
    HMODULE proxy{}, net{}, sdk_target{};
    auto add_game_plan = [&](std::string_view owner, std::vector<HookRequest> requests) {
        append_hooks(game_requests, owner, std::move(requests), snapshot);
    };
    for(const auto& module:game_modules) {
        if(!config.enabled(module.id)) { log.write(std::string(module.id)+": explicitly disabled"); continue; }
        auto check=module.check(identity);
        if(check.status!=rf::Status::ok) {
            log.write(std::string(module.id)+": NOT ACTIVE: "+std::string(check.reason));
            return check.status;
        }
        try {
            if (std::string_view(module.id) == "multiplayer_group_cache") {
                RONModBaseHookConflictV1 conflict{};
                const auto shared = multiplayer_group_cache::request_shared(plugin_host, &conflict);
                if (shared) {
                    if (*shared == RONMODBASE_HOOK_GROUP_OK) {
                        snapshot.mark_active(module.id);
                        log.write("multiplayer_group_cache: using shared sent-group cache service");
                    } else if (*shared == RONMODBASE_HOOK_GROUP_CONFLICT)
                        log.write(std::string("multiplayer_group_cache: shared registration conflicts with ") +
                                  conflict.owner.owner);
                    else
                        log.write("multiplayer_group_cache: shared registration unavailable (status " +
                                  std::to_string(*shared) + ")");
                    continue;
                }
            }
            if (std::string_view(module.id) == "multiplayer_drop_resend") {
                RONModBaseHookConflictV1 conflict{};
                const auto shared = multiplayer_drop_resend::subscribe_shared(plugin_host, reinterpret_cast<std::uintptr_t>(host),
                                                                              &conflict);
                if (shared) {
                    if (*shared == RONMODBASE_HOOK_GROUP_OK) snapshot.mark_active(module.id);
                    else if (*shared == RONMODBASE_HOOK_GROUP_CONFLICT)
                        log.write(std::string("multiplayer_drop_resend: shared registration conflicts with ") +
                                  conflict.owner.owner);
                    else
                        log.write("multiplayer_drop_resend: shared registration unavailable");
                    continue;
                }
            }
            add_game_plan(module.id, module.hooks(identity));
        } catch (const std::exception& ex) {
            log.write("Hook preflight rejected " + std::string(module.id) + " in "
                + rf::utf8(image_name.wstring()) + ": " + ex.what());
            return rf::Status::hook_error;
        }
    }
    if(config.enabled("multiplayer_create_error")) {
        safetyhook::MidHookFn observer=nullptr;
        // Both features use the same instruction. Preserve diagnostics in
        // the composed callback and submit the site once.
        if (snapshot.status("multiplayer_diagnostics") == RF_FEATURE_ACTIVE) {
            const auto it = std::ranges::find(game_requests, "mp_ui_modal_done", &HookRequest::name);
            if (it == game_requests.end() || it->feature_id != "multiplayer_diagnostics" ||
                it->rva != 0x55f031 || it->kind != HookKind::mid_hook)
                throw std::runtime_error("Unexpected create-result diagnostic contract");
            observer=reinterpret_cast<safetyhook::MidHookFn>(it->destination);
            game_requests.erase(it);
        }
        auto requests = rf::multiplayer_create_error::hooks_at(reinterpret_cast<std::uintptr_t>(host), observer);
        if (observer)
            for (auto& hook : requests) hook.feature_id = "multiplayer_create_error, multiplayer_diagnostics";
        add_game_plan("multiplayer_create_error", std::move(requests));
    }
    if(config.enabled("multiplayer_ready_slot_guard") && !config.enabled("multiplayer_connection_deadline")) {
        add_game_plan("multiplayer_ready_slot_guard", rf::multiplayer_ready_slot_guard::hooks(reinterpret_cast<std::uintptr_t>(host)));
    }
    if (selects_target(config, FeatureTarget::proxy)) {
        proxy=GetModuleHandleW(L"CrossplayProxy.dll");
        if(!proxy) { log.write("Proxy hooks refused: DLL not loaded"); return rf::Status::unsupported_build; }
        auto proxy_path=rf::module_path(proxy);
        auto proxy_identity=rf::inspect_binary(proxy_path);
        log.write("Proxy="+rf::utf8(proxy_path)+" SHA256="+proxy_identity.sha256+" GUID="+proxy_identity.guid+" age="+std::to_string(proxy_identity.age));
        if(!rf::multiplayer_diagnostics::is_proxy(proxy_identity)) return rf::Status::unsupported_build;
        if(config.enabled("multiplayer_start_attempt")) {
            HMODULE pinned_proxy{};
            if(!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS|GET_MODULE_HANDLE_EX_FLAG_PIN,
                reinterpret_cast<LPCWSTR>(proxy),&pinned_proxy)) return rf::Status::internal_error;
            namespace start=rf::multiplayer_start_attempt;
            start::prepare(reinterpret_cast<std::uintptr_t>(host),reinterpret_cast<std::uintptr_t>(proxy));
            if(config.enabled("multiplayer_connection_deadline")) {
                rf::multiplayer_connection_deadline::connect_session_tracking();
                add_game_plan("multiplayer_connection_deadline", rf::multiplayer_connection_deadline::hooks(reinterpret_cast<std::uintptr_t>(host)));
            }
            add_game_plan("multiplayer_start_attempt", start::game_hooks());
            auto callbacks=start::proxy_hooks();
            append_hooks(proxy_requests, "multiplayer_start_attempt", std::move(callbacks), snapshot);
        }
        if(config.enabled("multiplayer_lifecycle")) {
            namespace creation=rf::multiplayer_creation_attempt;
            auto sdk=GetModuleHandleW(L"PlayFabMultiplayerWin.dll");
            if(!sdk) { log.write("Lifecycle refused: PlayFab DLL not loaded"); return rf::Status::unsupported_build; }
            auto sdk_identity=rf::inspect_binary(rf::module_path(sdk));
            if(sdk_identity.sha256!="3a6e7a0fadce8c9ddb5da8a571de4c58fb9f040faf6a5f68c9962d93e4c4fad8"
                || sdk_identity.guid!="adb1a626-007f-4f2f-9970-b98f736401d8" || sdk_identity.age!=1
                || sdk_identity.machine!=IMAGE_FILE_MACHINE_I386) {
                log.write("Lifecycle refused: unsupported PlayFab identity"); return rf::Status::unsupported_build;
            }
            const auto base=reinterpret_cast<std::uintptr_t>(proxy);
            auto leave=GetProcAddress(sdk,"PFLobbyLeave");
            if(reinterpret_cast<std::uintptr_t>(leave)!=reinterpret_cast<std::uintptr_t>(sdk)+0x15640
                || *reinterpret_cast<std::uintptr_t*>(base+0x981bc)!=reinterpret_cast<std::uintptr_t>(leave)) {
                log.write("Lifecycle refused: unexpected PFLobbyLeave import/export binding"); return rf::Status::unsupported_build;
            }
            // Native entry points and weak-control callbacks must outlive retained contexts.
            HMODULE pinned_dependency{};
            for(auto dependency:{proxy,sdk}) if(!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS|GET_MODULE_HANDLE_EX_FLAG_PIN,
                reinterpret_cast<LPCWSTR>(dependency),&pinned_dependency)) return rf::Status::internal_error;
            lifecycle.observer=std::make_unique<creation::ThreadBoundObserver>(reinterpret_cast<creation::LeaveLobby>(leave),
                reinterpret_cast<creation::ClearLobby>(base+0x372f0),base+0x9c0fc,reinterpret_cast<creation::ResetNetwork>(base+0x20390));
            auto requests=creation::lifecycle_hooks_at(base);
            append_hooks(proxy_requests, "multiplayer_lifecycle", std::move(requests), snapshot);
            creation::set_observer(lifecycle.observer.get());
            if(config.enabled("multiplayer_lobby_admission")) {
                admission.prepare(base,reinterpret_cast<creation::LeaveLobby>(leave),reinterpret_cast<creation::ClearLobby>(base+0x372f0));
                const auto& extra=admission.hooks();
                append_hooks(proxy_requests, "multiplayer_lobby_admission", extra, snapshot);
            }
        }
        if(config.enabled("multiplayer_diagnostics")) {
            auto diagnostics=rf::multiplayer_diagnostics::proxy_hooks();
            append_hooks(proxy_requests, "multiplayer_diagnostics", std::move(diagnostics), snapshot);
            const auto chat=rf::multiplayer_diagnostics::chat_proxy_hooks();
            append_hooks(proxy_requests, "multiplayer_diagnostics", chat, snapshot);
        }
        if(config.enabled("multiplayer_lock_order")) {
            auto sdk=GetModuleHandleW(L"PlayFabMultiplayerWin.dll");
            if(!sdk)return rf::Status::unsupported_build;
            auto sdk_identity=rf::inspect_binary(rf::module_path(sdk));
            // Ordering relies on this SDK's single active per-lobby queue.
            if(sdk_identity.sha256!="3a6e7a0fadce8c9ddb5da8a571de4c58fb9f040faf6a5f68c9962d93e4c4fad8"
                || sdk_identity.guid!="adb1a626-007f-4f2f-9970-b98f736401d8" || sdk_identity.age!=1
                || sdk_identity.machine!=IMAGE_FILE_MACHINE_I386)
                return rf::Status::unsupported_build;
            auto requests=rf::multiplayer_lock_order::hooks_at(reinterpret_cast<std::uintptr_t>(proxy));
            append_hooks(proxy_requests, "multiplayer_lock_order", std::move(requests), snapshot);
        }
        if(config.enabled("multiplayer_rejoin_chain")) {
            if(!rf::multiplayer_rejoin_chain::supported(proxy_identity)) return rf::Status::unsupported_build;
            append_hooks(proxy_requests, "multiplayer_rejoin_chain",
                         rf::multiplayer_rejoin_chain::hooks_at(reinterpret_cast<std::uintptr_t>(proxy)), snapshot);
        }
        if(config.enabled("multiplayer_rejoin_cache")) {
            if(!rf::multiplayer_rejoin_window::supported_proxy(proxy_identity)) return rf::Status::unsupported_build;
            append_hooks(proxy_requests, "multiplayer_rejoin_cache",
                         rf::multiplayer_rejoin_window::proxy_hooks_at(reinterpret_cast<std::uintptr_t>(proxy)), snapshot);
        }
        if(config.enabled("multiplayer_endpoint_identity")) {
            HMODULE pinned_proxy{};
            if(!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS|GET_MODULE_HANDLE_EX_FLAG_PIN,
                reinterpret_cast<LPCWSTR>(proxy),&pinned_proxy)) return rf::Status::internal_error;
            auto requests=rf::multiplayer_endpoint_identity::hooks_at(reinterpret_cast<std::uintptr_t>(proxy));
            append_hooks(proxy_requests, "multiplayer_endpoint_identity", std::move(requests), snapshot);
        }
        if(config.enabled("multiplayer_member_batch")) {
            auto batch=rf::multiplayer_member_batch::hooks_at(reinterpret_cast<std::uintptr_t>(proxy));
            append_hooks(proxy_requests, "multiplayer_member_batch", std::move(batch), snapshot);
        }
        if(config.enabled("multiplayer_member_removed")) {
            auto removal=rf::multiplayer_member_removed::hooks_at(reinterpret_cast<std::uintptr_t>(proxy));
            append_hooks(proxy_requests, "multiplayer_member_removed", std::move(removal), snapshot);
        }
        if(config.enabled("multiplayer_mod_description")) {
            auto routing=rf::multiplayer_mod_description::proxy_hooks_at(reinterpret_cast<std::uintptr_t>(proxy));
            append_hooks(proxy_requests, "multiplayer_mod_description", std::move(routing), snapshot);
        }
        if(config.enabled("multiplayer_saved_transition")) {
            auto saved=rf::multiplayer_saved_transition::hooks_at(reinterpret_cast<std::uintptr_t>(proxy));
            append_hooks(proxy_requests, "multiplayer_saved_transition", std::move(saved), snapshot);
        }
        if(config.enabled("multiplayer_owner_guard")) {
            auto owner=rf::multiplayer_owner_guard::hooks_at(reinterpret_cast<std::uintptr_t>(proxy));
            append_hooks(proxy_requests, "multiplayer_owner_guard", std::move(owner), snapshot);
        }
        if(config.enabled("multiplayer_join_failure")) {
            auto join=rf::multiplayer_join_failure::hooks_at(reinterpret_cast<std::uintptr_t>(proxy));
            append_hooks(proxy_requests, "multiplayer_join_failure", std::move(join), snapshot);
        }
        if(config.enabled("multiplayer_session_failure")) {
            auto session=rf::multiplayer_session_failure::hooks_at(reinterpret_cast<std::uintptr_t>(proxy));
            append_hooks(proxy_requests, "multiplayer_session_failure", std::move(session), snapshot);
        }
        if(config.enabled("multiplayer_context_retention")) {
            auto retention=rf::multiplayer_context_retention::hooks_at(reinterpret_cast<std::uintptr_t>(proxy));
            append_hooks(proxy_requests, "multiplayer_context_retention", std::move(retention), snapshot);
        }
        if(config.enabled("multiplayer_rejoin_guard")) {
            rejoin.prepare(reinterpret_cast<std::uintptr_t>(proxy));
            const auto& requests=rejoin.hooks();
            append_hooks(proxy_requests, "multiplayer_rejoin_guard", requests, snapshot);
        }
        if(config.enabled("multiplayer_update_completion")) {
            updates.prepare(static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(proxy)));
            auto requests=updates.hooks();
            append_hooks(proxy_requests, "multiplayer_update_completion", std::move(requests), snapshot);
        }
        if(config.enabled("multiplayer_rejected_update")) {
            if(!rf::multiplayer_callback_lifetime::supported(proxy_identity)) return rf::Status::unsupported_build;
            auto requests=rf::multiplayer_callback_lifetime::rejected_update_hooks_at(reinterpret_cast<std::uintptr_t>(proxy));
            append_hooks(proxy_requests, "multiplayer_rejected_update", std::move(requests), snapshot);
        }
        if(config.enabled("multiplayer_rejected_create")) {
            if(!rf::multiplayer_callback_lifetime::supported(proxy_identity)) return rf::Status::unsupported_build;
            auto requests=rf::multiplayer_callback_lifetime::rejected_create_hooks_at(reinterpret_cast<std::uintptr_t>(proxy));
            append_hooks(proxy_requests, "multiplayer_rejected_create", std::move(requests), snapshot);
        }
        if(config.enabled("multiplayer_rejected_leave")) {
            if(!rf::multiplayer_callback_lifetime::supported(proxy_identity)) return rf::Status::unsupported_build;
            auto requests=rf::multiplayer_callback_lifetime::rejected_leave_hooks_at(reinterpret_cast<std::uintptr_t>(proxy));
            append_hooks(proxy_requests, "multiplayer_rejected_leave", std::move(requests), snapshot);
        }
        if(config.enabled("multiplayer_rejected_join")) {
            if(!rf::multiplayer_callback_lifetime::supported(proxy_identity)) return rf::Status::unsupported_build;
            auto requests=rf::multiplayer_callback_lifetime::rejected_join_hooks_at(reinterpret_cast<std::uintptr_t>(proxy));
            append_hooks(proxy_requests, "multiplayer_rejected_join", std::move(requests), snapshot);
        }
        if(config.enabled("multiplayer_rejected_lock")) {
            if(!rf::multiplayer_callback_lifetime::supported(proxy_identity)) return rf::Status::unsupported_build;
            auto requests=rf::multiplayer_callback_lifetime::rejected_lock_hooks_at(reinterpret_cast<std::uintptr_t>(proxy));
            append_hooks(proxy_requests, "multiplayer_rejected_lock", std::move(requests), snapshot);
        }
        if(config.enabled("multiplayer_rejected_kick")) {
            if(!rf::multiplayer_callback_lifetime::supported(proxy_identity)) return rf::Status::unsupported_build;
            auto requests=rf::multiplayer_callback_lifetime::rejected_kick_hooks_at(reinterpret_cast<std::uintptr_t>(proxy));
            append_hooks(proxy_requests, "multiplayer_rejected_kick", std::move(requests), snapshot);
        }
        if(config.enabled("multiplayer_rejected_clear_self")) {
            if(!rf::multiplayer_callback_lifetime::supported(proxy_identity)) return rf::Status::unsupported_build;
            auto requests=rf::multiplayer_callback_lifetime::rejected_clear_self_hooks_at(reinterpret_cast<std::uintptr_t>(proxy));
            append_hooks(proxy_requests, "multiplayer_rejected_clear_self", std::move(requests), snapshot);
        }
        if(config.enabled("multiplayer_rejected_find")) {
            if(!rf::multiplayer_callback_lifetime::supported(proxy_identity)) return rf::Status::unsupported_build;
            auto requests=rf::multiplayer_callback_lifetime::rejected_find_hooks_at(reinterpret_cast<std::uintptr_t>(proxy));
            append_hooks(proxy_requests, "multiplayer_rejected_find", std::move(requests), snapshot);
        }
        if(config.enabled("multiplayer_create_pre_submit") || config.enabled("multiplayer_text_transport")) {
            // Exact Proxy hash/GUID/Age gate above; preserve native callable code for process lifetime.
            HMODULE pinned_proxy{};
            if(!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS|GET_MODULE_HANDLE_EX_FLAG_PIN,
                reinterpret_cast<LPCWSTR>(proxy),&pinned_proxy)) return rf::Status::internal_error;
            auto requests=rf::multiplayer_text_codec::create_entry_hooks_at(reinterpret_cast<std::uintptr_t>(proxy));
            append_hooks(proxy_requests, config.enabled("multiplayer_text_transport") ? "multiplayer_text_transport" : "multiplayer_create_pre_submit", std::move(requests), snapshot);
        }
        if(config.enabled("multiplayer_name_slot")) {
            if(!rf::multiplayer_name_slot::supported(proxy_identity)) return rf::Status::unsupported_build;
            HMODULE pinned_proxy{};
            if(!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS|GET_MODULE_HANDLE_EX_FLAG_PIN,
                reinterpret_cast<LPCWSTR>(proxy),&pinned_proxy)) return rf::Status::internal_error;
            auto requests=rf::multiplayer_name_slot::hooks_at(reinterpret_cast<std::uintptr_t>(proxy));
            append_hooks(proxy_requests, "multiplayer_name_slot", std::move(requests), snapshot);
        }
        if(config.enabled("multiplayer_invitation_intent")) {
            // Exact proxy identity was checked above; keep branch targets mapped.
            HMODULE pinned_proxy{};
            if(!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS|GET_MODULE_HANDLE_EX_FLAG_PIN,
                reinterpret_cast<LPCWSTR>(proxy),&pinned_proxy)) return rf::Status::internal_error;
            auto requests=rf::multiplayer_invitation_completion::intent_hooks_at(reinterpret_cast<std::uintptr_t>(proxy));
            append_hooks(proxy_requests, "multiplayer_invitation_intent", std::move(requests), snapshot);
        }
        if(config.enabled("multiplayer_search_recovery")) {
            if(!rf::multiplayer_search_recovery::supported(proxy_identity)) return rf::Status::unsupported_build;
            HMODULE pinned_proxy{};
            if(!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS|GET_MODULE_HANDLE_EX_FLAG_PIN,
                reinterpret_cast<LPCWSTR>(proxy),&pinned_proxy)) return rf::Status::internal_error;
            // The bundle owns the failure exit too; do not install the standalone request twice.
            auto requests=rf::multiplayer_search_recovery::hooks_at(reinterpret_cast<std::uintptr_t>(proxy));
            append_hooks(proxy_requests, "multiplayer_search_recovery", std::move(requests), snapshot);
        }
        else if(config.enabled("multiplayer_search_failure")) {
            if(!rf::multiplayer_search_failure::supported(proxy_identity)) return rf::Status::unsupported_build;
            auto requests=rf::multiplayer_search_failure::hooks_at(reinterpret_cast<std::uintptr_t>(proxy));
            append_hooks(proxy_requests, "multiplayer_search_failure", std::move(requests), snapshot);
        }
        if(config.enabled("multiplayer_text_transport")) {
            namespace codec=rf::multiplayer_text_codec;
            const auto base=reinterpret_cast<std::uintptr_t>(proxy);
            // One transaction owns both directions and the shared receive sites.
            for(const auto& requests:{codec::cache_protocol_hooks_at(base),codec::dto_unicode_hooks_at(base),codec::routed_receiver_hooks_at(base),codec::sender_hooks_at(base),codec::update_entry_hooks_at(base)})
                append_hooks(proxy_requests, "multiplayer_text_transport", requests, snapshot);
        }
        else if(config.enabled("multiplayer_receiver_array") || config.enabled("multiplayer_receiver_cache_move")) {
            if(!rf::multiplayer_text_codec::receiver_supported(proxy_identity)) return rf::Status::unsupported_build;
            auto requests=rf::multiplayer_text_codec::receiver_hooks_at(reinterpret_cast<std::uintptr_t>(proxy),config.enabled("multiplayer_receiver_cache_move"));
            append_hooks(proxy_requests, config.enabled("multiplayer_receiver_cache_move") ? "multiplayer_receiver_cache_move" : "multiplayer_receiver_array", std::move(requests), snapshot);
        }
        if(config.enabled("multiplayer_reserved_sentinel")) {
            if(!rf::multiplayer_text_codec::sentinel_supported(proxy_identity)) return rf::Status::unsupported_build;
            auto requests=rf::multiplayer_text_codec::sentinel_hooks_at(reinterpret_cast<std::uintptr_t>(proxy));
            append_hooks(proxy_requests, "multiplayer_reserved_sentinel", std::move(requests), snapshot);
        }
        if(config.enabled("multiplayer_callback_lifetime")) {
            if(!rf::multiplayer_callback_lifetime::supported(proxy_identity)) return rf::Status::unsupported_build;
            auto requests=rf::multiplayer_callback_lifetime::hooks_at(reinterpret_cast<std::uintptr_t>(proxy));
            append_hooks(proxy_requests, "multiplayer_callback_lifetime", std::move(requests), snapshot);
        }
        if(config.enabled("multiplayer_event_batch")) {
            if(!rf::multiplayer_event_batch::supported(proxy_identity)) return rf::Status::unsupported_build;
            std::vector<rf::HookRequest> requests;
            if(config.enabled("multiplayer_update_completion")) {
                auto pump=std::find_if(proxy_requests.begin(),proxy_requests.end(),[](const auto& h){return h.name=="update_pump";});
                if(pump==proxy_requests.end()) throw std::runtime_error("Missing shared update pump");
                requests=rf::multiplayer_event_batch::composed_hooks_at(reinterpret_cast<std::uintptr_t>(proxy),*pump);
                proxy_requests.erase(pump);
            } else requests=rf::multiplayer_event_batch::hooks_at(reinterpret_cast<std::uintptr_t>(proxy));
            for (auto& hook : requests)
                if (hook.name == "event_batch_update_pump")
                    hook.feature_id = "multiplayer_event_batch, multiplayer_update_completion";
            append_hooks(proxy_requests, "multiplayer_event_batch", std::move(requests), snapshot);
        }
    }
    if(config.enabled("multiplayer_lobby_admission"))
        rf::multiplayer_lobby_admission::compose_join_return_hooks(proxy_requests);
    if (selects_target(config, FeatureTarget::net)) {
        net=GetModuleHandleW(L"CrossplayNetLib.dll");
        if(!net) { log.write("NetLib hooks refused: NetLib not loaded"); return rf::Status::unsupported_build; }
        auto net_path=rf::module_path(net);
        auto net_identity=rf::inspect_binary(net_path);
        log.write("NetLib="+rf::utf8(net_path)+" SHA256="+net_identity.sha256+" GUID="+net_identity.guid+" age="+std::to_string(net_identity.age));
        if((config.enabled("multiplayer_capacity") && !rf::multiplayer_capacity::supported(net_identity))
            || (config.enabled("multiplayer_departure_identity") && !rf::multiplayer_departure_identity::supported(net_identity))
            || (config.enabled("multiplayer_timeout_identity") && !rf::multiplayer_timeout_identity::supported(net_identity))
            || (config.enabled("multiplayer_tick_wrap") && !rf::multiplayer_tick_wrap::supported(net_identity))
            || (config.enabled("multiplayer_offline_check") && !rf::multiplayer_offline_check::supported(net_identity))
            || (config.enabled("multiplayer_rejoin_window") && !rf::multiplayer_rejoin_window::supported_net(net_identity))
            || (config.enabled("multiplayer_stall_guard") && !rf::multiplayer_stall_guard::supported(net_identity))
            || (config.enabled("multiplayer_cache_replay") && !rf::multiplayer_cache_replay::supported(net_identity))
            || (config.enabled("multiplayer_cache_session_reset") && !rf::multiplayer_cache_session_reset::supported(net_identity))
            || (config.enabled("multiplayer_host_roles") && (!rf::multiplayer_host_roles::supported_net(net_identity) || !rf::multiplayer_host_roles::supported_rise(identity)))
            || (config.enabled("multiplayer_log_capacity") && !rf::multiplayer_log_capacity::supported(net_identity))
            || (config.enabled("multiplayer_join_lifetime") && !rf::multiplayer_join_lifetime::supported(net_identity))) return rf::Status::unsupported_build;
        HMODULE pinned_net{};
        if(!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS|GET_MODULE_HANDLE_EX_FLAG_PIN,
            reinterpret_cast<LPCWSTR>(net),&pinned_net)) return rf::Status::internal_error;
        if(config.enabled("multiplayer_capacity"))
            append_hooks(net_requests, "multiplayer_capacity",
                         rf::multiplayer_capacity::hooks_at(reinterpret_cast<std::uintptr_t>(net)), snapshot);
        if(config.enabled("multiplayer_log_capacity")) {
            auto requests=rf::multiplayer_log_capacity::hooks_at(reinterpret_cast<std::uintptr_t>(net));
            append_hooks(net_requests, "multiplayer_log_capacity", std::move(requests), snapshot);
        }
        if(config.enabled("multiplayer_departure_identity")) {
            auto requests=rf::multiplayer_departure_identity::hooks_at(reinterpret_cast<std::uintptr_t>(net));
            append_hooks(net_requests, "multiplayer_departure_identity", std::move(requests), snapshot);
        }
        if(config.enabled("multiplayer_tick_wrap")) {
            auto requests=rf::multiplayer_tick_wrap::hooks_at(reinterpret_cast<std::uintptr_t>(net));
            append_hooks(net_requests, "multiplayer_tick_wrap", std::move(requests), snapshot);
        }
        // Separate site in the same check_pulse; composes with the two tick_wrap hooks.
        if(config.enabled("multiplayer_offline_check")) {
            auto requests=rf::multiplayer_offline_check::hooks_at(reinterpret_cast<std::uintptr_t>(net));
            append_hooks(net_requests, "multiplayer_offline_check", std::move(requests), snapshot);
        }
        // Separate sites in the constructor, close and check_pulse; no overlap with tick_wrap,
        // offline_check, timeout_identity or the cache_replay constructor entry hook.
        if(config.enabled("multiplayer_rejoin_window")) {
            auto requests=rf::multiplayer_rejoin_window::net_hooks_at(reinterpret_cast<std::uintptr_t>(net));
            append_hooks(net_requests, "multiplayer_rejoin_window", std::move(requests), snapshot);
        }
        if(config.enabled("multiplayer_stall_guard")) {
            auto requests=rf::multiplayer_stall_guard::hooks_at(reinterpret_cast<std::uintptr_t>(net));
            append_hooks(net_requests, "multiplayer_stall_guard", std::move(requests), snapshot);
        }
        if(config.enabled("multiplayer_timeout_identity")) {
            auto requests=rf::multiplayer_timeout_identity::hooks_at(reinterpret_cast<std::uintptr_t>(net));
            append_hooks(net_requests, "multiplayer_timeout_identity", std::move(requests), snapshot);
        }
        if(config.enabled("multiplayer_cache_replay")) {
            auto requests=rf::multiplayer_cache_replay::hooks_at(reinterpret_cast<std::uintptr_t>(net));
            append_hooks(net_requests, "multiplayer_cache_replay", std::move(requests), snapshot);
        }
        if(config.enabled("multiplayer_cache_session_reset")) {
            auto requests=rf::multiplayer_cache_session_reset::hooks_at(reinterpret_cast<std::uintptr_t>(net));
            append_hooks(net_requests, "multiplayer_cache_session_reset", std::move(requests), snapshot);
        }
        if(config.enabled("multiplayer_host_roles")) {
            auto requests=rf::multiplayer_host_roles::net_hooks_at(reinterpret_cast<std::uintptr_t>(net));
            append_hooks(net_requests, "multiplayer_host_roles", std::move(requests), snapshot);
            add_game_plan("multiplayer_host_roles", rf::multiplayer_host_roles::rise_hooks_at(reinterpret_cast<std::uintptr_t>(host),reinterpret_cast<std::uintptr_t>(net)));
            add_game_plan("multiplayer_host_roles",
                     rf::multiplayer_host_roles::staging_join_hooks_at(reinterpret_cast<std::uintptr_t>(host)));
        }
        if(config.enabled("multiplayer_join_lifetime")) {
            auto requests=rf::multiplayer_join_lifetime::hooks_at(reinterpret_cast<std::uintptr_t>(net));
            append_hooks(net_requests, "multiplayer_join_lifetime", std::move(requests), snapshot);
        }
    }
    if (selects_target(config, FeatureTarget::sdk)) {
        auto sdk=GetModuleHandleW(L"PlayFabMultiplayerWin.dll");
        if(!sdk) { log.write("Handle uniqueness refused: PlayFab DLL not loaded"); return rf::Status::unsupported_build; }
        auto sdk_path=rf::module_path(sdk);auto sdk_identity=rf::inspect_binary(sdk_path);
        log.write("PlayFab="+rf::utf8(sdk_path)+" SHA256="+sdk_identity.sha256+" GUID="+sdk_identity.guid+" age="+std::to_string(sdk_identity.age));
        if(!rf::multiplayer_handle_uniqueness::supported(sdk_identity)) return rf::Status::unsupported_build;
        HMODULE pinned_sdk{};
        if(!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS|GET_MODULE_HANDLE_EX_FLAG_PIN,
            reinterpret_cast<LPCWSTR>(sdk),&pinned_sdk)) return rf::Status::internal_error;
        sdk_target=sdk;
        append_hooks(sdk_requests, "multiplayer_handle_uniqueness",
                     rf::multiplayer_handle_uniqueness::producer_hooks_at(reinterpret_cast<std::uintptr_t>(sdk)), snapshot);
        auto guard=rf::multiplayer_handle_uniqueness::hooks_at(reinterpret_cast<std::uintptr_t>(sdk));
        append_hooks(sdk_requests, "multiplayer_handle_uniqueness", std::move(guard), snapshot);
    }
    if (plugin_support::submit(plugin_host, host, "multiplayer_fixes", game_requests) ||
        (proxy && plugin_support::submit(plugin_host, proxy, "multiplayer_fixes", proxy_requests)) ||
        (net && plugin_support::submit(plugin_host, net, "multiplayer_fixes", net_requests)) ||
        (sdk_target && plugin_support::submit(plugin_host, sdk_target, "multiplayer_fixes", sdk_requests)))
        return Status::hook_error;
    snapshot.apply_bundles();
    return Status::ok;
}

void Prepared::log_active(Log& log) const {
    for (const auto& module : game_modules)
        if (snapshot.status(module.id) == RF_FEATURE_ACTIVE) log.write(std::string(module.id) + ": active");
    for (const auto id : {"multiplayer_create_error", "multiplayer_ready_slot_guard", "multiplayer_connection_deadline"})
        if (snapshot.status(id) == RF_FEATURE_ACTIVE) log.write(std::string(id) + ": active");
    if(config.enabled("multiplayer_lobby_admission")) log.write("multiplayer_lobby_admission: active; failed game-Join cache admission reports failure and rolls back its own lobby");
    if(config.enabled("multiplayer_lifecycle")) log.write("multiplayer_lifecycle: active; owner thread binds on first creation callback");
    if(config.enabled("multiplayer_start_attempt")) log.write("multiplayer_start_attempt: active; owner thread binds on first start/cancel callback");
    if(config.enabled("multiplayer_callback_lifetime")) log.write("multiplayer_callback_lifetime: active; detached Context cleanup on callback exceptions");
    if(config.enabled("multiplayer_rejected_update")) log.write("multiplayer_rejected_update: active; detached context released on immediate update rejection");
    if(config.enabled("multiplayer_rejected_create")) log.write("multiplayer_rejected_create: active; detached context released on immediate create rejection");
    if(config.enabled("multiplayer_rejected_leave")) log.write("multiplayer_rejected_leave: active; detached context released on immediate leave rejection");
    if(config.enabled("multiplayer_rejected_join")) log.write("multiplayer_rejected_join: active; detached context released on immediate join rejection");
    if(config.enabled("multiplayer_rejected_lock")) log.write("multiplayer_rejected_lock: active; detached context released on immediate lock rejection");
    if(config.enabled("multiplayer_rejected_kick")) log.write("multiplayer_rejected_kick: active; detached context released on immediate kick rejection");
    if(config.enabled("multiplayer_rejected_clear_self")) log.write("multiplayer_rejected_clear_self: active; detached context released on immediate ClearSelf rejection");
    if(config.enabled("multiplayer_rejected_find")) log.write("multiplayer_rejected_find: active; detached context released on immediate Find rejection");
    if(config.enabled("multiplayer_text_transport")) log.write("multiplayer_text_transport: active; marked game transport with legacy/chat passthrough, tracked receive caches and Create/Update recovery");
    if(config.enabled("multiplayer_receiver_cache_move")) log.write("multiplayer_receiver_cache_move: active; received maps transferred without redundant allocation; receiver array cleanup included");
    if(config.enabled("multiplayer_receiver_array")) log.write("multiplayer_receiver_array: active; owned receiver arrays released on decoder/consumer exceptions");
    if(config.enabled("multiplayer_create_pre_submit")) log.write("multiplayer_create_pre_submit: active; report local game-Create failures before callback registration exactly once");
    if(config.enabled("multiplayer_name_slot")) log.write("multiplayer_name_slot: active; reserve empty name before public serialization");
    if(config.enabled("multiplayer_invitation_intent")) log.write("multiplayer_invitation_intent: active; defer missing-member intent, discard on successful game clear; no HTTP retry");
    if(config.enabled("multiplayer_search_recovery")) log.write("multiplayer_search_recovery: active; transactional search lists, typed failure routing and bundled failure exit");
    if(config.enabled("multiplayer_search_failure")) log.write("multiplayer_search_failure: active; failed searches do not report success");
    if(config.enabled("multiplayer_reserved_sentinel")) log.write("multiplayer_reserved_sentinel: active; reserved EOP values preserved; packed end marker unchanged");
    if(config.enabled("multiplayer_event_batch")) log.write("multiplayer_event_batch: active; stable event snapshot and one completion attempt; session recovery not implied");
    if(config.enabled("multiplayer_update_completion")) log.write("multiplayer_update_completion: active; requires observed fresh Qloc construction; publication deadline 15000ms");
    if(config.enabled("multiplayer_diagnostics")) log.write("multiplayer_diagnostics_proxy: active");
    if(config.enabled("multiplayer_member_batch")) log.write("multiplayer_member_batch: active");
    if(config.enabled("multiplayer_lock_order")) log.write("multiplayer_lock_order: active; cached equality cannot bypass queued lock changes");
    if(config.enabled("multiplayer_endpoint_identity")) log.write("multiplayer_endpoint_identity: active; obsolete destruction preserves replacement endpoint");
    if(config.enabled("multiplayer_member_removed")) log.write("multiplayer_member_removed: active");
    if(config.enabled("multiplayer_owner_guard")) log.write("multiplayer_owner_guard: active");
    if(config.enabled("multiplayer_mod_description")) log.write("multiplayer_mod_description: private routing active");
    if(config.enabled("multiplayer_saved_transition")) log.write("multiplayer_saved_transition: active");
    if(config.enabled("multiplayer_rejoin_guard")) log.write("multiplayer_rejoin_guard: active; retry/result/flush bound to connection lifetime");
    if(config.enabled("multiplayer_join_failure")) log.write("multiplayer_join_failure: active");
    if(config.enabled("multiplayer_session_failure")) log.write("multiplayer_session_failure: active");
    if(config.enabled("multiplayer_context_retention")) log.write("multiplayer_context_retention: active; timed-out context addresses reserved until process exit");
    if(config.enabled("multiplayer_tick_wrap")) log.write("multiplayer_tick_wrap: active; wrap-safe pulse and timeout comparisons");
    if(config.enabled("multiplayer_stall_guard")) log.write("multiplayer_stall_guard: active; stalls over 3 s checked within continuous timeout intervals");
    if(config.enabled("multiplayer_rejoin_window")) log.write("multiplayer_rejoin_window: active; peer timeout 60 s, local offline window 55 s; all players need the same setting");
    if(config.enabled("multiplayer_rejoin_chain")) log.write("multiplayer_rejoin_chain: active; one rejoin chain per outage, 60 s window from the first loss");
    if(config.enabled("multiplayer_rejoin_cache")) log.write("multiplayer_rejoin_cache: active; 8 cached command broadcasts for the rejoin flush");
    if(config.enabled("multiplayer_offline_check")) log.write("multiplayer_offline_check: active; remote pulses since check start count as connectivity besides WinINet");
    if(config.enabled("multiplayer_host_roles")) {
        log.write("multiplayer_host_roles: active; owner publication and native player/system roles reconciled");
        log.write("multiplayer_staging_join_owner: active; staging guest with local owner follows native failed join");
    }
    if(config.enabled("multiplayer_join_lifetime")) log.write("multiplayer_join_lifetime: active; unpublished player released on name/ID copy exception");
    if(config.enabled("multiplayer_capacity")) log.write("multiplayer_capacity: active; bounds player admission before allocation; session recovery not implied");
    if(config.enabled("multiplayer_departure_identity")) log.write("multiplayer_departure_identity: active; received self-departure resolves current sender; local timeout/drop paths unchanged");
    if(config.enabled("multiplayer_cache_session_reset")) log.write("multiplayer_cache_session_reset: active; successful disconnect discards old player lists; NOT_INITED bypasses preserved");
    if(config.enabled("multiplayer_cache_replay")) log.write("multiplayer_cache_replay: active; cache completion belongs to its original invocation; stale-session clearing and receiver reconciliation remain separate");
    if(config.enabled("multiplayer_timeout_identity")) log.write("multiplayer_timeout_identity: active; timeout candidates retain identity across roster changes; pulse eligibility and release policy unchanged");
    if (config.enabled("multiplayer_log_capacity"))
        log.write("multiplayer_log_capacity: active; native log text bounded to 511 characters plus terminator");
    if (config.enabled("multiplayer_handle_uniqueness")) log.write("multiplayer_handle_uniqueness: active");
}

// Native callbacks and their bindings live until the process exits. During a
// failed launch, the host calls abort only after rolling back their hooks.
Prepared* prepared{};

std::uint32_t __stdcall prepare(const RoNFixesPluginHostV1* host) noexcept {
    return plugin_support::prepare(host, [](const RoNFixesPluginHostV1& services) -> std::uint32_t {
        const auto identity = inspect_binary(services.game_exe);
        if (!is_ee2024(identity)) return static_cast<std::uint32_t>(Status::unsupported_build);
        if (prepared || !services.feature_enabled) return static_cast<std::uint32_t>(Status::invalid_request);
        Config config;
        for (const auto& feature : features)
            config.fixes.insert_or_assign(std::string(feature.id),
                services.feature_enabled(services.context, feature.id.data()) != 0);
        validate_dependencies(config);
        auto state = std::make_unique<Prepared>(std::move(config));
        Log log(services.log_path);
        const auto status = state->prepare(services, identity, log);
        if (status == Status::ok) prepared = state.release();
        return static_cast<std::uint32_t>(status);
    });
}

std::uint32_t __stdcall start(const RoNFixesPluginHostV1* host) noexcept {
    if (!prepared || !host || host->size != sizeof(RoNFixesPluginHostV1) || !host->log_path)
        return static_cast<std::uint32_t>(Status::invalid_request);
    try {
        Log log(host->log_path);
        prepared->log_active(log);
        // The NetLib object already exists when the hooks are installed; its timeout was written
        // before the constructor hook. Apply the longer timeout once through the native setter.
        if (prepared->config.enabled("multiplayer_rejoin_window")) {
            const auto net = reinterpret_cast<std::uintptr_t>(GetModuleHandleW(L"CrossplayNetLib.dll"));
            const bool applied = net && rf::multiplayer_rejoin_window::apply_to_current(net);
            log.write(applied ? "multiplayer_rejoin_window: current NetLib timeout set to 60000 ms"
                              : "multiplayer_rejoin_window: no NetLib object yet; constructor hook applies 60000 ms");
        }
    } catch (...) {
        return static_cast<std::uint32_t>(Status::internal_error);
    }
    return 0;
}

std::uint32_t __stdcall feature_status(const char* id) noexcept {
    if (!prepared || !id || !std::string_view(id).starts_with("multiplayer_")) return RF_FEATURE_UNKNOWN;
    return prepared->snapshot.status(id);
}

void __stdcall abort() noexcept { delete std::exchange(prepared, nullptr); }

constexpr RoNFixesPluginV1 descriptor{
    sizeof(RoNFixesPluginV1), "multiplayer_fixes", "1.0.0", 1, nullptr, nullptr,
    prepare, start, feature_status, abort, declared_features.data(),
};
}
}

#pragma comment(linker, "/EXPORT:RoNFixesGetPluginV1=_RoNFixesGetPluginV1@0")
#pragma comment(linker, "/EXPORT:RoNFixesGetPluginNetworkModeV1=_RoNFixesGetPluginNetworkModeV1@4")
extern "C" const RoNFixesPluginV1* __stdcall RoNFixesGetPluginV1(void) {
    return &rf::multiplayer_fixes::descriptor;
}

extern "C" std::uint32_t __stdcall RoNFixesGetPluginNetworkModeV1(const char* id) {
    using namespace rf::multiplayer_fixes;
    const auto index = id ? feature_index(id) : feature_count;
    // Keep this optional export compatible with the pinned V1 SDK.
    return index == feature_count || features[index].network_required ? 1u : 0u;
}
