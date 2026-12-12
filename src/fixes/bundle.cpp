#include "fixes/bundle.hpp"
#include "core/module.hpp"
#include "core/platform.hpp"
#include <algorithm>
#include <cstring>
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
#include "fixes/game_restart/module.hpp"
#include "fixes/graphics_device_diagnostics/module.hpp"
#include "fixes/multiplayer_capacity/module.hpp"
#include "fixes/multiplayer_ready_slot_guard/module.hpp"
#include "fixes/multiplayer_connection_deadline/module.hpp"
#include "fixes/multiplayer_departure_identity/module.hpp"
#include "fixes/multiplayer_timeout_identity/module.hpp"
#include "fixes/multiplayer_tick_wrap/module.hpp"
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

namespace rf::bundled_fixes {
namespace {
void append_hooks(std::vector<rf::HookRequest>& batch, std::string_view owner,
                  std::vector<rf::HookRequest> requests, rf::FeatureSnapshot& snapshot) {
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
    void retain() noexcept { (void)observer.release(); }
};
}

struct Bundle::State {
    struct Plan { std::string id; std::vector<HookRequest> requests; };

    multiplayer_lobby_admission::Binding admission;
    game_restart::Binding restart;
    LifecycleBinding lifecycle;
    multiplayer_rejoin_guard::Binding rejoin;
    multiplayer_update_completion::Binding updates;
    std::unique_ptr<HookManager> manager;
    std::unique_ptr<HookManager> proxy_manager;
    std::unique_ptr<HookManager> net_manager;
    std::unique_ptr<HookManager> sdk_manager;
    std::vector<Plan> plans;
    std::vector<HookRequest> proxy_requests;
    std::vector<HookRequest> net_requests;
    std::vector<HookRequest> sdk_requests;
};

Bundle::Bundle() : state_(std::make_unique<State>()) {}
Bundle::~Bundle() = default;

Status Bundle::prepare(const Config& config, const BuildIdentity& identity, HMODULE host,
                       std::wstring_view image_name, std::uint32_t restart_mapping,
                       FeatureSnapshot& snapshot, Log& log) {
    auto& [admission, restart, lifecycle, rejoin, updates, manager, proxy_manager, net_manager, sdk_manager,
           plans, proxy_requests, net_requests, sdk_requests] = *state_;
    manager = std::make_unique<HookManager>(host, identity.image_size, utf8(image_name));
    auto add_plan = [&](std::string_view owner, std::vector<rf::HookRequest> requests,
                        std::string_view plan_id = {}) {
        if (requests.empty()) return;
        State::Plan plan{std::string(plan_id.empty() ? owner : plan_id), {}};
        append_hooks(plan.requests, owner, std::move(requests), snapshot);
        plans.push_back(std::move(plan));
    };
    for(const auto& module:rf::registered_modules()) {
        if(!config.enabled(module.id)) { log.write(std::string(module.id)+": explicitly disabled"); continue; }
        auto check=module.check(identity);
        if(check.status!=rf::Status::ok) {
            log.write(std::string(module.id)+": NOT ACTIVE: "+std::string(check.reason));
            return check.status;
        }
        try {
            add_plan(module.id, module.hooks(identity));
        } catch (const std::exception& ex) {
            log.write("Hook preflight rejected " + std::string(module.id) + " in "
                + rf::utf8(image_name) + ": " + ex.what());
            return rf::Status::hook_error;
        }
    }
    if (restart_mapping) {
        auto mapping = reinterpret_cast<HANDLE>(static_cast<std::uintptr_t>(restart_mapping));
        if (config.enabled("game_restart")) {
            add_plan("game_restart", restart.prepare(reinterpret_cast<std::uintptr_t>(host), mapping));
        } else {
            rf::Handle unused_channel(mapping);
        }
    }
    if(config.enabled("multiplayer_create_error")) {
        safetyhook::MidHookFn observer=nullptr;
        // Both modules own the same instruction: retain the diagnostic callback in one hook.
        for(auto& plan:plans) if(plan.id=="multiplayer_diagnostics") {
            auto it=std::find_if(plan.requests.begin(),plan.requests.end(),[](const auto& item){return item.name=="mp_ui_modal_done";});
            if(it==plan.requests.end() || it->rva!=0x55f031 || it->kind!=rf::HookKind::mid_hook)
                throw std::runtime_error("Unexpected create-result diagnostic contract");
            observer=reinterpret_cast<safetyhook::MidHookFn>(it->destination);
            plan.requests.erase(it);
        }
        auto requests = rf::multiplayer_create_error::hooks_at(reinterpret_cast<std::uintptr_t>(host), observer);
        if (observer)
            for (auto& hook : requests) hook.feature_id = "multiplayer_create_error, multiplayer_diagnostics";
        add_plan("multiplayer_create_error", std::move(requests));
    }
    if(config.enabled("multiplayer_ready_slot_guard") && !config.enabled("multiplayer_connection_deadline")) {
        add_plan("multiplayer_ready_slot_guard", rf::multiplayer_ready_slot_guard::hooks(reinterpret_cast<std::uintptr_t>(host)));
    }
    if (rf::selects_target(config, rf::FeatureTarget::proxy)) {
        auto proxy=GetModuleHandleW(L"CrossplayProxy.dll");
        if(!proxy) { log.write("Proxy hooks refused: DLL not loaded"); return rf::Status::unsupported_build; }
        auto proxy_path=rf::module_path(proxy);
        auto proxy_identity=rf::inspect_binary(proxy_path);
        log.write("Proxy="+rf::utf8(proxy_path)+" SHA256="+proxy_identity.sha256+" GUID="+proxy_identity.guid+" age="+std::to_string(proxy_identity.age));
        if(!rf::multiplayer_diagnostics::is_proxy(proxy_identity)) return rf::Status::unsupported_build;
        proxy_manager=std::make_unique<rf::HookManager>(proxy,proxy_identity.image_size,"CrossplayProxy.dll");
        if(config.enabled("multiplayer_start_attempt")) {
            HMODULE pinned_proxy{};
            if(!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS|GET_MODULE_HANDLE_EX_FLAG_PIN,
                reinterpret_cast<LPCWSTR>(proxy),&pinned_proxy)) return rf::Status::internal_error;
            namespace start=rf::multiplayer_start_attempt;
            start::prepare(reinterpret_cast<std::uintptr_t>(host),reinterpret_cast<std::uintptr_t>(proxy));
            if(config.enabled("multiplayer_connection_deadline")) {
                rf::multiplayer_connection_deadline::connect_session_tracking();
                add_plan("multiplayer_connection_deadline", rf::multiplayer_connection_deadline::hooks(reinterpret_cast<std::uintptr_t>(host)));
            }
            add_plan("multiplayer_start_attempt", start::game_hooks());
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
    if (rf::selects_target(config, rf::FeatureTarget::net)) {
        auto net=GetModuleHandleW(L"CrossplayNetLib.dll");
        if(!net) { log.write("NetLib hooks refused: NetLib not loaded"); return rf::Status::unsupported_build; }
        auto net_path=rf::module_path(net);
        auto net_identity=rf::inspect_binary(net_path);
        log.write("NetLib="+rf::utf8(net_path)+" SHA256="+net_identity.sha256+" GUID="+net_identity.guid+" age="+std::to_string(net_identity.age));
        if((config.enabled("multiplayer_capacity") && !rf::multiplayer_capacity::supported(net_identity))
            || (config.enabled("multiplayer_departure_identity") && !rf::multiplayer_departure_identity::supported(net_identity))
            || (config.enabled("multiplayer_timeout_identity") && !rf::multiplayer_timeout_identity::supported(net_identity))
            || (config.enabled("multiplayer_tick_wrap") && !rf::multiplayer_tick_wrap::supported(net_identity))
            || (config.enabled("multiplayer_cache_replay") && !rf::multiplayer_cache_replay::supported(net_identity))
            || (config.enabled("multiplayer_cache_session_reset") && !rf::multiplayer_cache_session_reset::supported(net_identity))
            || (config.enabled("multiplayer_host_roles") && (!rf::multiplayer_host_roles::supported_net(net_identity) || !rf::multiplayer_host_roles::supported_rise(identity)))
            || (config.enabled("multiplayer_log_capacity") && !rf::multiplayer_log_capacity::supported(net_identity))
            || (config.enabled("multiplayer_join_lifetime") && !rf::multiplayer_join_lifetime::supported(net_identity))) return rf::Status::unsupported_build;
        HMODULE pinned_net{};
        if(!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS|GET_MODULE_HANDLE_EX_FLAG_PIN,
            reinterpret_cast<LPCWSTR>(net),&pinned_net)) return rf::Status::internal_error;
        net_manager=std::make_unique<rf::HookManager>(net,net_identity.image_size,"CrossplayNetLib.dll");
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
            add_plan("multiplayer_host_roles", rf::multiplayer_host_roles::rise_hooks_at(reinterpret_cast<std::uintptr_t>(host),reinterpret_cast<std::uintptr_t>(net)));
            add_plan("multiplayer_host_roles",
                     rf::multiplayer_host_roles::staging_join_hooks_at(reinterpret_cast<std::uintptr_t>(host)),
                     "multiplayer_staging_join_owner");
        }
        if(config.enabled("multiplayer_join_lifetime")) {
            auto requests=rf::multiplayer_join_lifetime::hooks_at(reinterpret_cast<std::uintptr_t>(net));
            append_hooks(net_requests, "multiplayer_join_lifetime", std::move(requests), snapshot);
        }
    }
    if (rf::selects_target(config, rf::FeatureTarget::sdk)) {
        auto sdk=GetModuleHandleW(L"PlayFabMultiplayerWin.dll");
        if(!sdk) { log.write("Handle uniqueness refused: PlayFab DLL not loaded"); return rf::Status::unsupported_build; }
        auto sdk_path=rf::module_path(sdk);auto sdk_identity=rf::inspect_binary(sdk_path);
        log.write("PlayFab="+rf::utf8(sdk_path)+" SHA256="+sdk_identity.sha256+" GUID="+sdk_identity.guid+" age="+std::to_string(sdk_identity.age));
        if(!rf::multiplayer_handle_uniqueness::supported(sdk_identity)) return rf::Status::unsupported_build;
        HMODULE pinned_sdk{};
        if(!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS|GET_MODULE_HANDLE_EX_FLAG_PIN,
            reinterpret_cast<LPCWSTR>(sdk),&pinned_sdk)) return rf::Status::internal_error;
        sdk_manager=std::make_unique<rf::HookManager>(sdk,sdk_identity.image_size,"PlayFabMultiplayerWin.dll");
        append_hooks(sdk_requests, "multiplayer_handle_uniqueness",
                     rf::multiplayer_handle_uniqueness::producer_hooks_at(reinterpret_cast<std::uintptr_t>(sdk)), snapshot);
        auto guard=rf::multiplayer_handle_uniqueness::hooks_at(reinterpret_cast<std::uintptr_t>(sdk));
        append_hooks(sdk_requests, "multiplayer_handle_uniqueness", std::move(guard), snapshot);
    }
    if (config.enabled("graphics_device_diagnostics")) {
        add_plan("graphics_device_diagnostics",
            rf::graphics_device_diagnostics::loader_requests(reinterpret_cast<std::uintptr_t>(host)),
            "graphics_device_diagnostics_loader");
    }
    // Reject conflicts across all selected modules before the first byte is changed.
    std::vector<rf::HookRequest> all;
    for(const auto& plan:plans) all.insert(all.end(),plan.requests.begin(),plan.requests.end());
    try {
        manager->validate(all);
        if(proxy_manager) proxy_manager->validate(proxy_requests);
        if(net_manager) net_manager->validate(net_requests);
        if(sdk_manager) sdk_manager->validate(sdk_requests);
    } catch (const std::exception& ex) {
        log.write(std::string("Hook preflight rejected: ") + ex.what());
        return Status::hook_error;
    }
    return Status::ok;
}

Status Bundle::start(const Config& config, Log& log) {
    auto& [admission, restart, lifecycle, rejoin, updates, manager, proxy_manager, net_manager, sdk_manager,
           plans, proxy_requests, net_requests, sdk_requests] = *state_;
    try {
        for(const auto& plan:plans) { manager->install(plan.id,plan.requests); log.write(plan.id+": active"); }
        if(proxy_manager) {
            proxy_manager->install("multiplayer_proxy",proxy_requests);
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
        }
        if(net_manager) {
            net_manager->install("multiplayer_net",net_requests);
            if(config.enabled("multiplayer_tick_wrap")) log.write("multiplayer_tick_wrap: active; wrap-safe pulse and timeout comparisons");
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
        }
        if(sdk_manager) sdk_manager->install("multiplayer_handle_uniqueness",sdk_requests);
    } catch(const std::exception& ex) { log.write(std::string("Hook rejected; rolling back: ")+ex.what()); return rf::Status::hook_error; }
    return Status::ok;
}

void Bundle::retain(const Config& config, Log& log) {
    auto& [admission, restart, lifecycle, rejoin, updates, manager, proxy_manager, net_manager, sdk_manager,
           plans, proxy_requests, net_requests, sdk_requests] = *state_;
    log.write("READY hooks="+std::to_string(manager->count()));
    if(proxy_manager) log.write("READY proxy_hooks="+std::to_string(proxy_manager->count()));
    if(net_manager) log.write("READY net_hooks="+std::to_string(net_manager->count()));
    if(config.enabled("multiplayer_log_capacity")) log.write("multiplayer_log_capacity: active; native log text bounded to511 characters plus terminator");
    if(sdk_manager) log.write("READY sdk_hooks="+std::to_string(sdk_manager->count())+"; multiplayer_handle_uniqueness: active");
    (void)sdk_manager.release();
    (void)proxy_manager.release();
    (void)net_manager.release();
    (void)manager.release();
    lifecycle.retain();
    rejoin.retain();
    updates.retain();
    admission.retain();
    restart.retain();
}
}
