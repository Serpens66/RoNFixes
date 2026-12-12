#include "core/config.hpp"
#include "core/features.hpp"
#include "core/module.hpp"
#include "core/platform.hpp"
#include "game/ee2024/build.hpp"
#include "hooks/manager.hpp"
#include <shellapi.h>
#include <algorithm>
#include <array>
#include <cstring>
#include <iostream>
#include <stdexcept>

namespace rf::save_load { ModuleCheck check(const BuildIdentity&); }
namespace rf::bark_trireme_damage { ModuleCheck check(const BuildIdentity&); }
namespace rf::object_mask_damage { ModuleCheck check(const BuildIdentity&); }

static void check(bool value,const char* label) { if(!value) throw std::runtime_error(label); }
template<class F> static void rejects(F&& f,const char* label) { bool failed=false; try { f(); } catch(const std::exception&) { failed=true; } check(failed,label); }
static DWORD WINAPI replacement() { return 99; }
static void mid(safetyhook::Context& context) { context.eax=41; }
int wmain(int argc,wchar_t** argv) {
    try {
        check(rf::sha256({})=="e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855","SHA256 empty");
        auto config=rf::parse_config("\xef\xbb\xbf[fixes]\r\nsetupwin_save_load=false\r\n");
        check(!config.enabled("setupwin_save_load"),"Disable fix");
        for (auto id : {"multiplayer_tick_wrap", "farther_zoom", "build_shift_click",
                        "build_right_click_cancel", "scale_click_drag_distance"}) {
            check(rf::Config{}.enabled(id), "New fix enabled by default");
            check(config.enabled(id), "Old INI inherits new fix default");
            check(!rf::parse_config(std::string("[fixes]\n")+id+"=false").enabled(id), "New fix explicit off");
        }
        check(rf::parse_config("").enabled("setupwin_save_load"),"Default requested fix");
        check(!rf::parse_config("").enabled("multiplayer_diagnostics"),"Diagnostics default off");
        check(rf::parse_config("[fixes]\nmultiplayer_diagnostics=true").enabled("multiplayer_diagnostics"),"Diagnostics opt in");
        rejects([]{rf::parse_config("[fixes]\nsetupwin_save_load=yes");},"Reject malformed boolean");
        check(!rf::parse_config("").enabled("multiplayer_pump_counter"),"Pump counter default off");
        check(rf::parse_config("[fixes]\nmultiplayer_pump_counter=true").enabled("multiplayer_pump_counter"),"Pump counter opt in");
        check(!rf::parse_config("").enabled("multiplayer_apply"),"Apply fix default off");
        check(!rf::parse_config("").enabled("multiplayer_lock_order"),"Lock ordering default off");
        check(rf::parse_config("[fixes]\nmultiplayer_lock_order=true\nmultiplayer_start_attempt=true").enabled("multiplayer_lock_order"),"Lock ordering opt in");
        {bool refused=false;try{rf::parse_config("[fixes]\nmultiplayer_lock_order=true");}catch(const std::exception&){refused=true;}check(refused,"Lock ordering requires callback tracking");}
        check(!rf::parse_config("").enabled("multiplayer_connection_deadline"),"Connection recovery default off");
        check(rf::parse_config("[fixes]\nmultiplayer_connection_deadline=true\nmultiplayer_start_attempt=true").enabled("multiplayer_connection_deadline"),"Connection recovery opt in with tracking");
        {bool refused=false;try{rf::parse_config("[fixes]\nmultiplayer_connection_deadline=true");}catch(const std::exception&){refused=true;}check(refused,"Connection recovery requires tracking");}
        check(!rf::parse_config("").enabled("multiplayer_timeout_identity"),"Timeout identity default off");
        check(rf::parse_config("[fixes]\nmultiplayer_timeout_identity=true").enabled("multiplayer_timeout_identity"),"Timeout identity opt in");
        check(!rf::parse_config("[fixes]\nmultiplayer_timeout_identity=false").enabled("multiplayer_timeout_identity"),"Timeout identity explicit off");
        check(!rf::parse_config("").enabled("multiplayer_cache_session_reset"),"Cache reset defaults off");
        rejects([]{rf::parse_config("[fixes]\nmultiplayer_cache_session_reset=true");},"Cache reset needs replay protection");
        rejects([]{rf::parse_config("[fixes]\nmultiplayer_cache_replay=false\nmultiplayer_cache_session_reset=true");},"Cache reset rejects explicitly disabled companion");
        check(rf::parse_config("[fixes]\nmultiplayer_cache_session_reset=true\nmultiplayer_cache_replay=true").enabled("multiplayer_cache_session_reset"),"Cache pair accepts reverse configuration order");
        check(rf::parse_config("[fixes]\nmultiplayer_cache_replay=true\nmultiplayer_cache_session_reset=true").enabled("multiplayer_cache_session_reset"),"Cache pair enabled");
        check(!rf::Config{}.enabled("multiplayer_log_capacity"),"Log capacity defaults off");
        check(!rf::Config{}.enabled("multiplayer_text_transport"),"Transport default off");
        const std::array transportDependencies{"multiplayer_lobby_admission","multiplayer_update_completion","multiplayer_lifecycle","multiplayer_callback_lifetime","multiplayer_event_batch","multiplayer_search_recovery","multiplayer_rejected_create","multiplayer_rejected_update"};
        for(unsigned missing=0;missing<=transportDependencies.size();++missing){
            std::string ini="[fixes]\nmultiplayer_text_transport=true\n";
            for(unsigned i=0;i<transportDependencies.size();++i)if(i!=missing)ini+=std::string(transportDependencies[i])+"=true\n";
            if(missing<transportDependencies.size())rejects([&]{rf::parse_config(ini);},"Transport dependency refused");
            else check(rf::parse_config(ini).enabled("multiplayer_text_transport"),"Complete transport opt in");
        }
        check(!rf::Config{}.enabled("multiplayer_receiver_cache_move"),"Receiver cache move defaults off");
        check(rf::parse_config("[fixes]\nmultiplayer_receiver_cache_move=true").enabled("multiplayer_receiver_cache_move"),"Receiver cache move opt in");
        check(!rf::parse_config("[fixes]\nmultiplayer_receiver_cache_move=false").enabled("multiplayer_receiver_cache_move"),"Receiver cache move explicit off");
        check(!rf::Config{}.enabled("multiplayer_create_pre_submit"),"Create pre-submit defaults off");
        check(rf::parse_config("[fixes]\nmultiplayer_create_pre_submit=true").enabled("multiplayer_create_pre_submit"),"Create pre-submit opt in");
        check(!rf::parse_config("[fixes]\nmultiplayer_create_pre_submit=false").enabled("multiplayer_create_pre_submit"),"Create pre-submit explicit off");
        check(!rf::Config{}.enabled("multiplayer_lobby_admission"),"Admission defaults off");
        rejects([]{rf::parse_config("[fixes]\nmultiplayer_lobby_admission=true");},"Admission needs its lifecycle and callback companions");
        check(!rf::Config{}.enabled("multiplayer_handle_uniqueness"),"Handle uniqueness defaults off");
        check(rf::parse_config("[fixes]\nmultiplayer_handle_uniqueness=true").enabled("multiplayer_handle_uniqueness"),"Handle uniqueness opt in");
        check(rf::parse_config("[fixes]\nmultiplayer_log_capacity=true").enabled("multiplayer_log_capacity"),"Log capacity opt in");
        check(!rf::Config{}.enabled("multiplayer_search_recovery"),"Search recovery defaults off");
        for(unsigned mask=0;mask<8;++mask){
            std::string cfg="[fixes]\nmultiplayer_search_recovery=";cfg+=(mask&1)?"true":"false";
            cfg+="\nmultiplayer_event_batch=";cfg+=(mask&2)?"true":"false";
            cfg+="\nmultiplayer_callback_lifetime=";cfg+=(mask&4)?"true":"false";
            bool rejected=false;
            try{auto parsed=rf::parse_config(cfg);check(parsed.enabled("multiplayer_search_recovery")==bool(mask&1),"Search option preserved");}
            catch(const std::exception&){rejected=true;}
            check(rejected==bool(((mask&1)&&!(mask&2))||((mask&2)&&!(mask&4))),"Search cleanup dependency matrix");
        }
        for(auto id:{"multiplayer_name_slot","multiplayer_invitation_intent","multiplayer_ready_slot_guard","multiplayer_cache_replay","multiplayer_member_removed","multiplayer_context_retention","multiplayer_lifecycle","multiplayer_create_error","multiplayer_session_failure","multiplayer_join_failure","multiplayer_owner_guard","multiplayer_start_attempt","multiplayer_mod_description","multiplayer_lobby_initialization"}) {
            check(!rf::parse_config("").enabled(id),"Additional proxy fix defaults off");
            check(rf::parse_config(std::string("[fixes]\n")+id+"=true").enabled(id),"Additional proxy fix opt in");
            check(!rf::parse_config(std::string("[fixes]\n")+id+"=false").enabled(id),"Additional proxy fix explicit off");
        }
        check(!rf::parse_config("").enabled("multiplayer_member_batch"),"Member batch default off");
        check(rf::parse_config("[fixes]\nmultiplayer_member_batch=true").enabled("multiplayer_member_batch"),"Member batch opt in");
        rejects([]{rf::parse_config("[fixes]\nunknown=true");},"Reject unknown key");
        rejects([]{rf::parse_config("[fixes]\nsetupwin_save_load=true\nsetupwin_save_load=false");},"Reject duplicate");
        for(auto arg:{L"",L"a b",L"x\"y",L"trailing\\",L"\\\\\"",L"Grüße"}) {
            int count{}; auto command=L"fixture "+rf::quote_argument(arg);
            auto parsed=CommandLineToArgvW(command.c_str(),&count);
            check(parsed!=nullptr,"Parse quoted argument"); bool correct=count==2 && std::wstring(parsed[1])==arg; LocalFree(parsed); check(correct,"Roundtrip argument");
        }
        auto own=rf::read_file(rf::module_path()); auto identity=rf::inspect_pe(own);
        check(identity.machine==IMAGE_FILE_MACHINE_I386 && !identity.guid.empty(),"PE32 fixture parse");
        check(!rf::is_ee2024(identity),"Unknown host rejected");
        rf::BuildIdentity known{rf::ee2024_hash,rf::ee2024_guid,1,IMAGE_FILE_MACHINE_I386};
        check(rf::is_ee2024(known),"Known complete identity");
        for(auto which:{0,1,2}) { auto bad=known; if(which==0) bad.sha256[0]='0'; if(which==1) bad.guid[0]='0'; if(which==2) bad.age=2; check(!rf::is_ee2024(bad),"Hash/GUID/age mismatch rejected"); }
        rejects([&]{rf::inspect_pe(std::span(own).first(20));},"Truncated PE rejected");
        auto corrupted=own; corrupted[0]=0; rejects([&]{rf::inspect_pe(corrupted);},"Malformed header rejected");
        check(rf::save_load::check(known).status == rf::Status::ok,
              "Audited early-check build accepted for experimental tests");
        check(rf::fix_plugin("multiplayer_lobby_initialization") == "multiplayer_fixes" &&
              rf::fix_plugin("multiplayer_pump_counter") == "multiplayer_fixes",
              "Lobby and pump options use the shared multiplayer package");

        for (const auto damage_check : {rf::bark_trireme_damage::check, rf::object_mask_damage::check}) {
            check(damage_check(known).status == rf::Status::ok, "Damage fix accepts the audited build");
            check(damage_check(identity).status == rf::Status::unsupported_build, "Damage fix rejects other builds");
        }
        check(!config.enabled("bark_trireme_damage") && !config.enabled("object_mask_damage"),
              "Damage fixes are opt-in");
        const auto bark_only = rf::parse_config("[fixes]\nbark_trireme_damage=true\n");
        const auto mask_only = rf::parse_config("[fixes]\nobject_mask_damage=true\n");
        check(bark_only.enabled("bark_trireme_damage") && !bark_only.enabled("object_mask_damage"),
              "Bark and Trireme fix is independent of the object mask fix");
        check(mask_only.enabled("object_mask_damage") && !mask_only.enabled("bark_trireme_damage"),
              "Object mask fix is independent of the Bark and Trireme fix");

        auto code=static_cast<std::uint8_t*>(VirtualAlloc(nullptr,4096,MEM_COMMIT|MEM_RESERVE,PAGE_EXECUTE_READWRITE));
        check(code!=nullptr,"Allocate fixture code");
        struct Free { void* p; ~Free(){VirtualFree(p,0,MEM_RELEASE);} } release{code};
        const std::vector<std::uint8_t> first{0xb8,7,0,0,0,0xc3}, second{0xb8,11,0,0,0,0xc3};
        std::copy(first.begin(),first.end(),code); std::copy(second.begin(),second.end(),code+64);
        const std::array<std::uint8_t,11> third{0xb8,7,0,0,0,0x90,0x90,0x90,0x90,0x90,0xc3};
        std::copy(third.begin(),third.end(),code+128); check(FlushInstructionCache(GetCurrentProcess(),code,4096)!=FALSE,"Flush fixture");
        auto call=[&](int offset) { return reinterpret_cast<DWORD(WINAPI*)()>(code+offset)(); };
        rf::HookManager manager(code,4096,"fixture.exe");
        rf::HookRequest one{"one",0,first,rf::HookKind::inline_hook,reinterpret_cast<void*>(replacement)};
        rf::HookRequest two{"two",64,second,rf::HookKind::inline_hook,reinterpret_cast<void*>(replacement)};
        one.feature_id="feature_one";
        two.feature_id="feature_two";
        const auto diagnostic = [&](std::span<const rf::HookRequest> requests) {
            try { manager.validate(requests); }
            catch(const std::runtime_error& error) { return std::string(error.what()); }
            return std::string{};
        };
        auto mismatch=two; mismatch.expected[1]=6;
        const std::array mismatching_plan{one, mismatch};
        const auto mismatch_reason=diagnostic(mismatching_plan);
        check(mismatch_reason.starts_with("Instruction bytes differ") &&
              mismatch_reason.contains("fixture.exe [feature_two] two at RVA 0x40"),
              "Byte mismatch identifies the binary, feature, hook and RVA");
        auto overlap=one;
        overlap.name="overlap";
        overlap.feature_id="feature_overlap";
        const std::array overlapping_plan{one, overlap};
        const auto overlap_reason=diagnostic(overlapping_plan);
        check(overlap_reason.starts_with("Overlapping requested hook contracts") &&
              overlap_reason.contains("fixture.exe [feature_one] one at RVA 0x0") &&
              overlap_reason.contains("fixture.exe [feature_overlap] overlap at RVA 0x0"),
              "Overlap identifies both hooks and their features");
        check(std::memcmp(code,first.data(),first.size())==0 &&
              std::memcmp(code+64,second.data(),second.size())==0 && manager.count()==0,
              "Rejected plans leave both hook sites untouched");
        std::array pair{one,two};
        rejects([&]{manager.install_test_failure("rollback",pair,1);},"Simulated second activation failure");
        check(call(0)==7 && call(64)==11 && manager.count()==0,"All enabled hooks rolled back");
        check(std::memcmp(code,first.data(),first.size())==0,"Original bytes restored");
        void* original=nullptr; one.original_out=&original;
        auto shares_receiver = two;
        shares_receiver.original_out = &original;
        const std::array duplicate_receivers{one, shares_receiver};
        rejects([&]{ manager.install("duplicate_receivers", duplicate_receivers); },
                "Distinct hooks cannot publish to the same original trampoline receiver");
        check(manager.count() == 0 && !original && call(0) == 7 && call(64) == 11,
              "Invalid receiver plan leaves code and original pointer untouched");
        manager.install("a",std::span(&one,1)); check(call(0)==99,"Real inline hook active");
        check(original && reinterpret_cast<DWORD(WINAPI*)()>(original)()==7,"Published original trampoline callable");
        const auto installed_reason=diagnostic(std::span(&overlap,1));
        check(installed_reason.starts_with("Hook conflicts with installed hook") &&
              installed_reason.contains("fixture.exe [feature_one] one at RVA 0x0") &&
              installed_reason.contains("fixture.exe [feature_overlap] overlap at RVA 0x0"),
              "Installed overlap identifies both hooks and their features");
        check(call(0)==99 && manager.count()==1,"Existing module retained after conflict");
        manager.remove("a"); check(call(0)==7 && manager.count()==0 && !original,"Removal restores original and clears receiver");
        rf::HookRequest middle{"middle",133,{0x90,0x90,0x90,0x90,0x90,0xc3},rf::HookKind::mid_hook,reinterpret_cast<void*>(mid)};
        manager.install("mid",std::span(&middle,1)); check(call(128)==41,"Real MidHook register edit");
        manager.remove("mid"); check(call(128)==7,"MidHook restore");
        check(rf::ranges_overlap(0xfffffff0,32,0xfffffffc,8),"Overlap arithmetic does not wrap");
        if(argc==2) {
            auto game=rf::inspect_binary(argv[1]); check(rf::is_ee2024(game),"Actual 2024 file identity");
            std::cout<<"Actual EE2024 hash/GUID/age matched (read-only)\n";
        }
        std::cout<<"PASS: config, quoting, PE, identity, audit gate, real hooks, conflict and activation rollback\n";
        return 0;
    } catch(const std::exception& ex) { std::cerr<<"FAIL: "<<ex.what()<<"\n"; return 1; }
}
