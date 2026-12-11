#include "fixes/multiplayer_text_codec/create_entry.hpp"
#include "fixes/multiplayer_lobby_admission/binding.hpp"
#include "fixes/multiplayer_lobby_admission/composition.hpp"
#include "fixes/multiplayer_lobby_admission/cache_boundary.hpp"
#include "fixes/multiplayer_lobby_admission/completion_boundary.hpp"
#include "fixes/multiplayer_lobby_admission/leave_native.hpp"
#include "fixes/multiplayer_handle_uniqueness/module.hpp"
#include "fixes/multiplayer_search_recovery/module.hpp"
#include "fixes/multiplayer_log_capacity/module.hpp"
#include "fixes/multiplayer_name_slot/module.hpp"
#include "fixes/multiplayer_invitation_completion/native_intent.hpp"
#include "fixes/multiplayer_search_failure/module.hpp"
#include "fixes/multiplayer_pump_counter/module.hpp"
#include "fixes/multiplayer_text_codec/receiver_hooks.hpp"
#include "fixes/multiplayer_text_codec/receive_routing.hpp"
#include "fixes/multiplayer_text_codec/sender_hooks.hpp"
#include "fixes/multiplayer_text_codec/update_entry.hpp"
#include "fixes/multiplayer_text_codec/cache_protocol_hooks.hpp"
#include "fixes/multiplayer_text_codec/dto_unicode_hooks.hpp"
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
#include "fixes/multiplayer_join_lifetime/module.hpp"
#include "fixes/multiplayer_host_roles/module.hpp"
#include "fixes/multiplayer_connection_deadline/module.hpp"
#include "fixes/multiplayer_rejoin_guard/binding.hpp"
#include "fixes/multiplayer_join_failure/module.hpp"
#include "fixes/multiplayer_lobby_initialization/module.hpp"
#include "fixes/multiplayer_mod_description/routing.hpp"
#include "core/platform.hpp"
#include "fixes/multiplayer_member_removed/module.hpp"
#include "fixes/multiplayer_context_retention/module.hpp"
#include "fixes/multiplayer_session_failure/module.hpp"
#include "fixes/multiplayer_owner_guard/module.hpp"
#include "fixes/multiplayer_saved_transition/module.hpp"
#include "fixes/multiplayer_capacity/module.hpp"
#include "fixes/multiplayer_departure_identity/module.hpp"
#include "fixes/multiplayer_timeout_identity/module.hpp"
#include "fixes/multiplayer_cache_replay/module.hpp"
#include "fixes/multiplayer_cache_session_reset/module.hpp"
#include "fixes/multiplayer_endpoint_identity/module.hpp"
#include "fixes/multiplayer_lock_order/module.hpp"
namespace rf::multiplayer_mod_description { std::vector<HookRequest> hooks_at(std::uintptr_t); }
#include "game/ee2024/build.hpp"
#include "fixes/multiplayer_creation_attempt/bundle.hpp"
#include "fixes/multiplayer_start_attempt/native.hpp"
#include "fixes/multiplayer_update_completion/native.hpp"
#include "fixes/multiplayer_update_completion/binding.hpp"
#include <windows.h>
#include <cstring>
#include <iostream>
#include <stdexcept>
#include <memory>
#include <algorithm>
namespace rf::multiplayer_diagnostics { bool is_proxy(const BuildIdentity&); std::vector<HookRequest> proxy_hooks(); std::vector<HookRequest> hooks(const BuildIdentity&); }
namespace rf::multiplayer_member_batch { std::vector<HookRequest> hooks_at(std::uintptr_t); }
void require(bool value,const char* message){if(!value)throw std::runtime_error(message);}
int wmain(int argc,wchar_t** argv) {
 unsigned char* image=nullptr;
 unsigned char* game_image=nullptr;
 try {
  require(argc==2,"expected CrossplayProxy.dll path");
  auto file=rf::read_file(argv[1]);auto identity=rf::inspect_pe(file);identity.sha256=rf::sha256(file);
  require(rf::multiplayer_diagnostics::is_proxy(identity),"unsupported proxy identity");
  auto wrong=identity;++wrong.age;require(!rf::multiplayer_diagnostics::is_proxy(wrong),"age gate");
  auto dos=reinterpret_cast<const IMAGE_DOS_HEADER*>(file.data());
  auto pe=reinterpret_cast<const IMAGE_NT_HEADERS32*>(file.data()+dos->e_lfanew);
  image=static_cast<unsigned char*>(VirtualAlloc(nullptr,identity.image_size,MEM_RESERVE|MEM_COMMIT,PAGE_EXECUTE_READWRITE));require(image!=nullptr,"allocation");
  memcpy(image,file.data(),pe->OptionalHeader.SizeOfHeaders);auto sections=IMAGE_FIRST_SECTION(pe);
  for(unsigned i=0;i<pe->FileHeader.NumberOfSections;++i)memcpy(image+sections[i].VirtualAddress,file.data()+sections[i].PointerToRawData,sections[i].SizeOfRawData);
  auto relocation=pe->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_BASERELOC];
  auto delta=static_cast<DWORD>(reinterpret_cast<std::uintptr_t>(image)-pe->OptionalHeader.ImageBase);
  for(DWORD pos=relocation.VirtualAddress;pos<relocation.VirtualAddress+relocation.Size;){
   auto block=reinterpret_cast<IMAGE_BASE_RELOCATION*>(image+pos);require(block->SizeOfBlock>=sizeof(*block),"relocation block");
   auto entries=reinterpret_cast<WORD*>(block+1);
   for(unsigned i=0;i<(block->SizeOfBlock-sizeof(*block))/2;++i){
    auto type=entries[i]>>12;require(type==IMAGE_REL_BASED_ABSOLUTE||type==IMAGE_REL_BASED_HIGHLOW,"relocation type");
    if(type==IMAGE_REL_BASED_HIGHLOW)*reinterpret_cast<DWORD*>(image+block->VirtualAddress+(entries[i]&0xfff))+=delta;
   }
   pos+=block->SizeOfBlock;
  }
  {
   auto base=reinterpret_cast<std::uintptr_t>(image);
   auto requests=rf::multiplayer_creation_attempt::lifecycle_hooks_at(base);require(requests.size()==26,"complete lifecycle bundle");
   rf::HookManager manager(image,identity.image_size);
   auto restored=[&]{
    require(manager.count()==0,"partial installation survived");
    for(const auto& h:requests){require(!memcmp(image+h.rva,h.expected.data(),h.expected.size()),"original bytes not restored");if(h.original_out)require(!*h.original_out,"dangling trampoline receiver");}
   };
   for(const auto& h:requests){
    image[h.rva]^=1;bool rejected=false;
    try{manager.install("lifecycle",requests);}catch(const std::exception&){rejected=true;}
    image[h.rva]^=1;require(rejected,"bad instruction accepted");restored();
   }
   for(unsigned i=0;i<requests.size();++i){
    bool rejected=false;try{manager.install_test_failure("lifecycle",requests,i);}catch(const std::exception&){rejected=true;}
    require(rejected,"injected failure accepted");restored();
   }
   manager.install("lifecycle",requests);require(manager.count()==26,"bundle installation");manager.remove("lifecycle");restored();
   for(auto extra:{rf::multiplayer_diagnostics::proxy_hooks(),rf::multiplayer_member_batch::hooks_at(base),rf::multiplayer_member_removed::hooks_at(base),rf::multiplayer_context_retention::hooks_at(base),rf::multiplayer_session_failure::hooks_at(base),rf::multiplayer_owner_guard::hooks_at(base)})requests.insert(requests.end(),extra.begin(),extra.end());
   require(requests.size()==33,"combined proxy bundle");manager.install("combined",requests);require(manager.count()==33,"combined installation");manager.remove("combined");restored();
   auto start=rf::multiplayer_start_attempt::proxy_hooks();
   require(start.size()==13,"start proxy contract count");
   requests.insert(requests.end(),start.begin(),start.end());
   require(requests.size()==46,"combined start proxy bundle");
   for(const auto& h:start){
    image[h.rva]^=1;bool rejected=false;
    try{manager.install("with_start",requests);}catch(const std::exception&){rejected=true;}
    image[h.rva]^=1;require(rejected,"bad start instruction accepted");restored();
   }
   for(unsigned i=0;i<requests.size();++i){
    bool rejected=false;try{manager.install_test_failure("with_start",requests,i);}catch(const std::exception&){rejected=true;}
    require(rejected,"combined start failure accepted");restored();
   }
   manager.install("with_start",requests);require(manager.count()==46,"46 hook installation");manager.remove("with_start");restored();
   // Runtime appends Start, Creation, Diagnostics, Batch, Removal, Owner,
   // Session and Retention in this exact order when all are enabled.
   std::rotate(requests.begin(),requests.begin()+33,requests.end());
   std::swap(requests[43],requests[45]);
   auto game_file=rf::read_file(std::filesystem::path(argv[1]).parent_path()/L"riseofnations.exe");
   auto game_identity=rf::inspect_pe(game_file);game_identity.sha256=rf::sha256(game_file);
   require(rf::is_ee2024(game_identity),"transaction EXE identity");
   auto game_dos=reinterpret_cast<const IMAGE_DOS_HEADER*>(game_file.data());
   auto game_pe=reinterpret_cast<const IMAGE_NT_HEADERS32*>(game_file.data()+game_dos->e_lfanew);
   game_image=static_cast<unsigned char*>(VirtualAlloc(nullptr,game_identity.image_size,MEM_RESERVE|MEM_COMMIT,PAGE_EXECUTE_READWRITE));
   require(game_image!=nullptr,"transaction EXE allocation");
   memcpy(game_image,game_file.data(),game_pe->OptionalHeader.SizeOfHeaders);
   auto game_sections=IMAGE_FIRST_SECTION(game_pe);
   for(unsigned i=0;i<game_pe->FileHeader.NumberOfSections;++i)
    memcpy(game_image+game_sections[i].VirtualAddress,game_file.data()+game_sections[i].PointerToRawData,game_sections[i].SizeOfRawData);
   auto game_reloc=game_pe->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_BASERELOC];
   auto game_delta=static_cast<DWORD>(reinterpret_cast<std::uintptr_t>(game_image)-game_pe->OptionalHeader.ImageBase);
   for(DWORD pos=game_reloc.VirtualAddress;pos<game_reloc.VirtualAddress+game_reloc.Size;){
    auto block=reinterpret_cast<IMAGE_BASE_RELOCATION*>(game_image+pos);require(block->SizeOfBlock>=sizeof(*block),"EXE relocation block");
    auto entries=reinterpret_cast<WORD*>(block+1);
    for(unsigned i=0;i<(block->SizeOfBlock-sizeof(*block))/2;++i){
     auto type=entries[i]>>12;require(type==IMAGE_REL_BASED_ABSOLUTE||type==IMAGE_REL_BASED_HIGHLOW,"EXE relocation type");
     if(type==IMAGE_REL_BASED_HIGHLOW)*reinterpret_cast<DWORD*>(game_image+block->VirtualAddress+(entries[i]&0xfff))+=game_delta;
    }
    pos+=block->SizeOfBlock;
   }
   const auto game_base=reinterpret_cast<std::uintptr_t>(game_image);
   rf::multiplayer_start_attempt::prepare(game_base,base);
   auto game_start=rf::multiplayer_start_attempt::game_hooks();
   auto diagnostics=rf::multiplayer_diagnostics::hooks(game_identity);
   auto check_game_restored=[&] {
    for(const auto& group:{diagnostics,game_start}) for(const auto& h:group)
     require(!memcmp(game_image+h.rva,h.expected.data(),h.expected.size()),"EXE survived failed proxy transaction");
   };
   for(unsigned failure=0;failure<=requests.size();++failure){
    bool rejected=false;
    try {
     // Same ownership order as Runtime: both managers unwind on a later failure.
     auto game_manager=std::make_unique<rf::HookManager>(game_image,game_identity.image_size);
     auto proxy_manager=std::make_unique<rf::HookManager>(image,identity.image_size);
     auto all_game=diagnostics;all_game.insert(all_game.end(),game_start.begin(),game_start.end());
     game_manager->validate(all_game);proxy_manager->validate(requests);
     game_manager->install("diagnostics",diagnostics);game_manager->install("start",game_start);
     if(failure<requests.size()) proxy_manager->install_test_failure("proxy",requests,failure);
     else {proxy_manager->install("proxy",requests);throw std::runtime_error("failure after both installations");}
    }catch(const std::exception&){rejected=true;}
    require(rejected,"transaction failure not injected");restored();check_game_restored();
    rf::multiplayer_start_attempt::prepare(game_base,base);
   }
   {
    rf::HookManager game_manager(game_image,game_identity.image_size);
    rf::HookManager proxy_manager(image,identity.image_size);
    game_manager.install("diagnostics",diagnostics);game_manager.install("start",game_start);
    proxy_manager.install("proxy",requests);
    require(game_manager.count()==diagnostics.size()+game_start.size() && proxy_manager.count()==46,"transaction retry installation");
   }
   restored();check_game_restored();
   std::cout<<"PASS two-module transaction: 47 failures after EXE activation restore both images and all receivers; repeated preparation and final retry succeed.\n";
   struct UpdateObserver final:rf::multiplayer_update_completion::NativeObserver {
    void captured(void*) noexcept override{}
    void copied(void*,void*) noexcept override{}
    void destroying(void*) noexcept override{}
    bool completion(void*,void**,std::int32_t*) override{return false;}
    void after_update(void*) override{}
   } update_observer;
   rf::multiplayer_update_completion::prepare_native(base,&update_observer);
   auto updates=rf::multiplayer_update_completion::native_hooks();
   rf::multiplayer_update_completion::Observer lifetime_observer(static_cast<std::uint32_t>(base));
   rf::multiplayer_update_completion::prepare_lifetime(&lifetime_observer);
   auto lifetime=rf::multiplayer_update_completion::lifetime_hooks();
   updates.insert(updates.end(),lifetime.begin(),lifetime.end());
   requests.insert(requests.end(),updates.begin(),updates.end());
   require(requests.size()==60,"combined update callback and lifetime hooks");
   for(const auto& h:updates){
    image[h.rva]^=1;bool rejected=false;
    try{manager.install("with_updates",requests);}catch(const std::exception&){rejected=true;}
    image[h.rva]^=1;require(rejected,"bad update instruction accepted");restored();
   }
   for(unsigned i=0;i<requests.size();++i){
    bool rejected=false;try{manager.install_test_failure("with_updates",requests,i);}catch(const std::exception&){rejected=true;}
    require(rejected,"update failure injection accepted");restored();
    rf::multiplayer_update_completion::prepare_native(base,&update_observer);
   }
   manager.install("with_updates",requests);require(manager.count()==60,"60 hook installation");
   manager.remove("with_updates");restored();
   std::cout<<"PASS 14 update callback/lifetime hooks with existing 46 hooks: 60 activation rollback boundaries, 14 byte mismatches, successful installation/removal. No original functions executed.\n";
   require(rf::multiplayer_update_completion::reset_native_preparation(&update_observer),"unused native preparation reset");
   require(rf::multiplayer_update_completion::reset_lifetime_preparation(&lifetime_observer),"unused lifetime preparation reset");
   requests.resize(46);
   auto service_guard=reinterpret_cast<std::int32_t*>(image+0xc3a84);
   require(*service_guard==0,"fixture service unexpectedly initialized");
   for(auto value:{-1,static_cast<std::int32_t>(0x80000001u)}){
    *service_guard=value;bool rejected=false;
    try{rf::multiplayer_update_completion::Binding binding;binding.prepare(static_cast<std::uint32_t>(base));}
    catch(const std::logic_error&){rejected=true;}
    *service_guard=0;require(rejected,"already constructed service accepted");restored();
   }
   auto check_update_restored=[&]{for(const auto& h:updates){
    require(!memcmp(image+h.rva,h.expected.data(),h.expected.size()),"update bytes survived binding rollback");
    if(h.original_out)require(!*h.original_out,"update trampoline survived binding rollback");
   }};
   for(unsigned failure=0;failure<=60;++failure){
    bool rejected=false;
    try{
     rf::multiplayer_update_completion::Binding binding;
     binding.prepare(static_cast<std::uint32_t>(base));
     auto full=requests;auto update_hooks=binding.hooks();full.insert(full.end(),update_hooks.begin(),update_hooks.end());
     rf::HookManager game_transaction(game_image,game_identity.image_size);
     rf::HookManager transaction(image,identity.image_size);
     game_transaction.install("diagnostics",diagnostics);game_transaction.install("start",game_start);
     if(failure<60)transaction.install_test_failure("binding",full,failure);
     else {transaction.install("binding",full);throw std::runtime_error("after all hooks");}
    }catch(const std::exception&){rejected=true;}
    require(rejected,"binding rollback failure missing");restored();check_update_restored();check_game_restored();
   }
   {
    rf::multiplayer_update_completion::Binding binding;binding.prepare(static_cast<std::uint32_t>(base));
    auto full=requests;auto update_hooks=binding.hooks();full.insert(full.end(),update_hooks.begin(),update_hooks.end());
    rf::HookManager transaction(image,identity.image_size);transaction.install("binding",full);
    require(transaction.count()==60,"binding retry failed");
   }
   restored();check_update_restored();
   std::cout<<"PASS concrete update Binding: 61 two-module rollback boundaries with fresh observer per retry, final installation/removal.\n";
   for(auto value:{-1,1}){
    *service_guard=value;bool rejected=false;
    try{rf::multiplayer_rejoin_guard::Binding binding;binding.prepare(base);}catch(const std::logic_error&){rejected=true;}
    *service_guard=0;require(rejected,"late rejoin installation accepted");
   }
   auto rejoin=rf::multiplayer_rejoin_guard::hooks_at(base);require(rejoin.size()==15,"rejoin hook count");
   auto join_failure=rf::multiplayer_join_failure::hooks_at(base);
   auto saved=rf::multiplayer_saved_transition::hooks_at(base);
   auto routing=rf::multiplayer_mod_description::proxy_hooks_at(base);
   rf::multiplayer_connection_deadline::connect_session_tracking();
   auto ready_guard=rf::multiplayer_connection_deadline::hooks(game_base);
   require(ready_guard.size()==10,"Connection recovery bundle hook count");
   auto initialization=rf::multiplayer_lobby_initialization::hooks_at(game_base);
   auto descriptions=rf::multiplayer_mod_description::hooks_at(game_base);
   auto endpoints=rf::multiplayer_endpoint_identity::hooks_at(base);
   require(endpoints.size()==1,"endpoint identity hook count");
   auto locks=rf::multiplayer_lock_order::hooks_at(base);
   require(locks.size()==1,"lock order hook count");
   endpoints.insert(endpoints.end(),locks.begin(),locks.end());
   require(rf::multiplayer_callback_lifetime::supported(identity),"callback lifetime identity");
   require(rf::multiplayer_event_batch::supported(identity),"event batch identity");
   require(rf::multiplayer_text_codec::sentinel_supported(identity),"sentinel identity");
   require(rf::multiplayer_search_failure::supported(identity),"search failure identity");
   require(rf::multiplayer_name_slot::supported(identity),"name slot identity");
   auto name_slot=rf::multiplayer_name_slot::hooks_at(base);
   require(name_slot.size()==1,"name slot hook count");
   endpoints.insert(endpoints.end(),name_slot.begin(),name_slot.end());
   auto invitation_intent=rf::multiplayer_invitation_completion::intent_hooks_at(base);
   require(invitation_intent.size()==4,"invitation intent hook count");
   endpoints.insert(endpoints.end(),invitation_intent.begin(),invitation_intent.end());
   auto search_failure=rf::multiplayer_search_failure::hooks_at(base);
   endpoints.insert(endpoints.end(),search_failure.begin(),search_failure.end());
   auto sentinel=rf::multiplayer_text_codec::sentinel_hooks_at(base);
   require(sentinel.size()==1,"sentinel hook count");
   endpoints.insert(endpoints.end(),sentinel.begin(),sentinel.end());
   auto rejection_hooks=rf::multiplayer_callback_lifetime::rejected_update_hooks_at(base);
   require(rejection_hooks.size()==1,"rejected update hook count");
   endpoints.insert(endpoints.end(),rejection_hooks.begin(),rejection_hooks.end());
   auto create_rejection_hooks=rf::multiplayer_callback_lifetime::rejected_create_hooks_at(base);
   require(create_rejection_hooks.size()==1,"rejected create hook count");
   endpoints.insert(endpoints.end(),create_rejection_hooks.begin(),create_rejection_hooks.end());
   auto leave_rejection_hooks=rf::multiplayer_callback_lifetime::rejected_leave_hooks_at(base);
   require(leave_rejection_hooks.size()==1,"rejected leave hook count");
   endpoints.insert(endpoints.end(),leave_rejection_hooks.begin(),leave_rejection_hooks.end());
   auto join_rejection_hooks=rf::multiplayer_callback_lifetime::rejected_join_hooks_at(base);
   require(join_rejection_hooks.size()==1,"rejected join hook count");
   endpoints.insert(endpoints.end(),join_rejection_hooks.begin(),join_rejection_hooks.end());
   auto lock_rejection_hooks=rf::multiplayer_callback_lifetime::rejected_lock_hooks_at(base);
   require(lock_rejection_hooks.size()==1,"rejected lock hook count");
   endpoints.insert(endpoints.end(),lock_rejection_hooks.begin(),lock_rejection_hooks.end());
   auto kick_rejection_hooks=rf::multiplayer_callback_lifetime::rejected_kick_hooks_at(base);
   require(kick_rejection_hooks.size()==1,"rejected kick hook count");
   endpoints.insert(endpoints.end(),kick_rejection_hooks.begin(),kick_rejection_hooks.end());
   auto clear_self_rejection_hooks=rf::multiplayer_callback_lifetime::rejected_clear_self_hooks_at(base);
   require(clear_self_rejection_hooks.size()==1,"rejected ClearSelf hook count");
   endpoints.insert(endpoints.end(),clear_self_rejection_hooks.begin(),clear_self_rejection_hooks.end());
   auto find_rejection_hooks=rf::multiplayer_callback_lifetime::rejected_find_hooks_at(base);
   require(find_rejection_hooks.size()==1,"rejected Find hook count");
   endpoints.insert(endpoints.end(),find_rejection_hooks.begin(),find_rejection_hooks.end());
   require(rf::multiplayer_text_codec::receiver_supported(identity),"receiver build identity");
   auto receiver_arrays=rf::multiplayer_text_codec::receiver_hooks_at(base,true);
   require(receiver_arrays.size()==8,"receiver array hook count");
   endpoints.insert(endpoints.end(),receiver_arrays.begin(),receiver_arrays.end());
   auto callback_cleanup=rf::multiplayer_callback_lifetime::hooks_at(base);
   auto event_batches=rf::multiplayer_event_batch::hooks_at(base);
   require(callback_cleanup.size()==2&&event_batches.size()==3,"ownership hook count");
   // Extend the auxiliary proxy group so every existing rollback boundary covers ownership too.
   endpoints.insert(endpoints.end(),callback_cleanup.begin(),callback_cleanup.end());
   require(saved.size()==2&&descriptions.size()==4&&routing.size()==1&&initialization.size()==1&&join_failure.size()==1,"new feature hook counts");
   auto compose_update=[&](std::vector<rf::HookRequest>& full){
    auto pump=std::find_if(full.begin(),full.end(),[](const auto& h){return h.name=="update_pump";});
    require(pump!=full.end(),"existing update pump missing");
    auto composed=rf::multiplayer_event_batch::composed_hooks_at(base,*pump);
    full.erase(pump);full.insert(full.end(),composed.begin(),composed.end());
    require(full.size()==108,"composed proxy hook count");
   };
   auto feature_restored=[&]{
    restored();check_update_restored();check_game_restored();
    for(const auto& h:event_batches)require(!memcmp(image+h.rva,h.expected.data(),h.expected.size()),"batch bytes survived rollback");
    for(const auto& h:rejoin){require(!memcmp(image+h.rva,h.expected.data(),h.expected.size()),"rejoin bytes survived rollback");if(h.original_out)require(!*h.original_out,"rejoin receiver survived rollback");}
    for(const auto& h:join_failure)require(!memcmp(image+h.rva,h.expected.data(),h.expected.size()),"join failure bytes survived rollback");
    for(const auto& h:routing)require(!memcmp(image+h.rva,h.expected.data(),h.expected.size()),"routing bytes survived rollback");
    for(const auto& h:saved)require(!memcmp(image+h.rva,h.expected.data(),h.expected.size()),"saved transition bytes survived rollback");
    for(const auto& h:ready_guard)require(!memcmp(game_image+h.rva,h.expected.data(),h.expected.size()),"Ready guard survived rollback");
    for(const auto& h:initialization)require(!memcmp(game_image+h.rva,h.expected.data(),h.expected.size()),"initialization bytes survived rollback");
    for(const auto& h:descriptions)require(!memcmp(game_image+h.rva,h.expected.data(),h.expected.size()),"description bytes survived rollback");
    for(const auto& h:endpoints){require(!memcmp(image+h.rva,h.expected.data(),h.expected.size()),"auxiliary proxy bytes survived rollback");if(h.original_out)require(!*h.original_out,"auxiliary trampoline survived rollback");}
   };
   for(unsigned failure=0;failure<=108;++failure){
    bool rejected=false;
    try{
     rf::multiplayer_update_completion::Binding binding;binding.prepare(static_cast<std::uint32_t>(base));
     rf::multiplayer_rejoin_guard::Binding rejoin_binding;rejoin_binding.prepare(base);
    auto full=requests;full.insert(full.begin()+43,saved.begin(),saved.end());full.insert(full.end(),routing.begin(),routing.end());full.insert(full.end(),join_failure.begin(),join_failure.end());full.insert(full.end(),rejoin.begin(),rejoin.end());
     auto update_hooks=binding.hooks();full.insert(full.end(),update_hooks.begin(),update_hooks.end());
     full.insert(full.end(),endpoints.begin(),endpoints.end());
     require(full.size()==93,"combined feature proxy count");
     if(failure==0){
      auto conflicting=full;conflicting.insert(conflicting.end(),event_batches.begin(),event_batches.end());
      rf::HookManager isolated(image,identity.image_size);bool overlap=false;
      try{isolated.validate(conflicting);}catch(const std::exception& e){overlap=std::string_view(e.what()).starts_with("Overlapping requested hook contracts:");}
      require(overlap,"known update_pump/event_batch_scope conflict was not rejected");
     }
     compose_update(full);
     rf::HookManager game_transaction(game_image,game_identity.image_size),transaction(image,identity.image_size);
     game_transaction.install("diagnostics",diagnostics);game_transaction.install("start",game_start);
     game_transaction.install("initialization",initialization);game_transaction.install("descriptions",descriptions);game_transaction.install("ready_guard",ready_guard);
     if(failure<108)transaction.install_test_failure("features",full,failure);
     else {transaction.install("features",full);throw std::runtime_error("after combined features");}
    }catch(const std::exception&){rejected=true;}
    require(rejected,"combined feature failure missing");feature_restored();
   }
   {
    rf::multiplayer_update_completion::Binding binding;binding.prepare(static_cast<std::uint32_t>(base));
    rf::multiplayer_rejoin_guard::Binding rejoin_binding;rejoin_binding.prepare(base);
    auto full=requests;full.insert(full.begin()+43,saved.begin(),saved.end());full.insert(full.end(),routing.begin(),routing.end());full.insert(full.end(),join_failure.begin(),join_failure.end());full.insert(full.end(),rejoin.begin(),rejoin.end());
    auto update_hooks=binding.hooks();full.insert(full.end(),update_hooks.begin(),update_hooks.end());
    full.insert(full.end(),endpoints.begin(),endpoints.end());
    compose_update(full);
    rf::HookManager game_transaction(game_image,game_identity.image_size),transaction(image,identity.image_size);
    game_transaction.install("diagnostics",diagnostics);game_transaction.install("start",game_start);
    game_transaction.install("initialization",initialization);game_transaction.install("descriptions",descriptions);game_transaction.install("ready_guard",ready_guard);transaction.install("features",full);
    require(game_transaction.count()==37&&transaction.count()==108,"combined feature retry failed");
   }
   feature_restored();
   std::cout<<"PASS feature coexistence including endpoint identity: 37 EXE plus 108 proxy hooks, 109 proxy/terminal rollback boundaries, final retry restores all bytes. No original code executed.\n";

   // Exercise failure in the new third module after EXE and proxy activation.
   auto net_file=rf::read_file(std::filesystem::path(argv[1]).parent_path()/L"CrossplayNetLib.dll");
   auto net_identity=rf::inspect_pe(net_file);net_identity.sha256=rf::sha256(net_file);
   require(rf::multiplayer_capacity::supported(net_identity),"NetLib identity");
   auto net_dos=reinterpret_cast<const IMAGE_DOS_HEADER*>(net_file.data());
   auto net_pe=reinterpret_cast<const IMAGE_NT_HEADERS32*>(net_file.data()+net_dos->e_lfanew);
   auto release_image=[](unsigned char* p){if(p)VirtualFree(p,0,MEM_RELEASE);};
   std::unique_ptr<unsigned char,decltype(release_image)> net_image(
    static_cast<unsigned char*>(VirtualAlloc(nullptr,net_identity.image_size,MEM_RESERVE|MEM_COMMIT,PAGE_EXECUTE_READWRITE)),release_image);
   require(bool(net_image),"NetLib allocation");
   memcpy(net_image.get(),net_file.data(),net_pe->OptionalHeader.SizeOfHeaders);
   auto net_sections=IMAGE_FIRST_SECTION(net_pe);
   for(unsigned i=0;i<net_pe->FileHeader.NumberOfSections;++i)
    memcpy(net_image.get()+net_sections[i].VirtualAddress,net_file.data()+net_sections[i].PointerToRawData,net_sections[i].SizeOfRawData);
   auto net_reloc=net_pe->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_BASERELOC];
   auto net_delta=static_cast<DWORD>(reinterpret_cast<std::uintptr_t>(net_image.get())-net_pe->OptionalHeader.ImageBase);
   for(DWORD pos=net_reloc.VirtualAddress;pos<net_reloc.VirtualAddress+net_reloc.Size;){
    auto block=reinterpret_cast<IMAGE_BASE_RELOCATION*>(net_image.get()+pos);require(block->SizeOfBlock>=sizeof(*block),"NetLib relocation block");
    auto entries=reinterpret_cast<WORD*>(block+1);
    for(unsigned i=0;i<(block->SizeOfBlock-sizeof(*block))/2;++i){
     auto type=entries[i]>>12;require(type==IMAGE_REL_BASED_ABSOLUTE||type==IMAGE_REL_BASED_HIGHLOW,"NetLib relocation type");
     if(type==IMAGE_REL_BASED_HIGHLOW)*reinterpret_cast<DWORD*>(net_image.get()+block->VirtualAddress+(entries[i]&0xfff))+=net_delta;
    }
    pos+=block->SizeOfBlock;
   }
   auto capacity=rf::multiplayer_capacity::hooks_at(reinterpret_cast<std::uintptr_t>(net_image.get()));
   require(capacity.size()==1,"capacity hook count");
   require(rf::multiplayer_departure_identity::supported(net_identity),"departure identity");
   auto departure=rf::multiplayer_departure_identity::hooks_at(reinterpret_cast<std::uintptr_t>(net_image.get()));
   capacity.insert(capacity.end(),departure.begin(),departure.end());
   require(rf::multiplayer_timeout_identity::supported(net_identity),"timeout identity");
   auto timeout=rf::multiplayer_timeout_identity::hooks_at(reinterpret_cast<std::uintptr_t>(net_image.get()));
   require(timeout.size()==6,"timeout hook count");
   capacity.insert(capacity.end(),timeout.begin(),timeout.end());
   require(rf::multiplayer_cache_replay::supported(net_identity),"cache replay identity");
   auto cache=rf::multiplayer_cache_replay::hooks_at(reinterpret_cast<std::uintptr_t>(net_image.get()));
   require(cache.size()==8,"cache replay hook count");
   capacity.insert(capacity.end(),cache.begin(),cache.end());
   auto reset=rf::multiplayer_cache_session_reset::hooks_at(reinterpret_cast<std::uintptr_t>(net_image.get()));
   require(reset.size()==1&&rf::multiplayer_cache_session_reset::supported(net_identity),"cache reset hook and identity");
   capacity.insert(capacity.end(),reset.begin(),reset.end());
   require(rf::multiplayer_host_roles::supported_net(net_identity),"host roles net identity");
   require(rf::multiplayer_host_roles::supported_rise(game_identity),"host roles rise identity");
   auto reject_identity=[](const rf::BuildIdentity& valid,auto check){
    auto bad=valid;bad.machine=0;require(!check(bad),"wrong machine accepted");
    bad=valid;bad.sha256="wrong";require(!check(bad),"wrong hash accepted");
    bad=valid;bad.guid="wrong";require(!check(bad),"wrong GUID accepted");
    bad=valid;++bad.age;require(!check(bad),"wrong PDB age accepted");
   };
   reject_identity(net_identity,rf::multiplayer_host_roles::supported_net);
   reject_identity(game_identity,rf::multiplayer_host_roles::supported_rise);
   auto roles=rf::multiplayer_host_roles::net_hooks_at(reinterpret_cast<std::uintptr_t>(net_image.get()));
   auto publication=rf::multiplayer_host_roles::rise_hooks_at(game_base,reinterpret_cast<std::uintptr_t>(net_image.get()));
   const auto staging_owner=rf::multiplayer_host_roles::staging_join_hooks_at(game_base);
   publication.insert(publication.end(),staging_owner.begin(),staging_owner.end());
   require(roles.size()==4&&publication.size()==2,"host role hook counts");
   capacity.insert(capacity.end(),roles.begin(),roles.end());
   require(rf::multiplayer_join_lifetime::supported(net_identity),"join lifetime identity");
   reject_identity(net_identity,rf::multiplayer_join_lifetime::supported);
   auto join_lifetime_hooks=rf::multiplayer_join_lifetime::hooks_at(reinterpret_cast<std::uintptr_t>(net_image.get()));
   require(join_lifetime_hooks.size()==4,"join lifetime hook count");
   capacity.insert(capacity.end(),join_lifetime_hooks.begin(),join_lifetime_hooks.end());
   const auto net_hook_count=static_cast<unsigned>(capacity.size());
   require(net_hook_count==25,"NetLib hook count");
   game_image[publication[0].rva]^=1;
   bool publication_rejected=false;
   try{rf::HookManager check(game_image,game_identity.image_size);check.validate(publication);}catch(const std::exception&){publication_rejected=true;}
   game_image[publication[0].rva]^=1;
   require(publication_rejected,"wrong publication signature accepted");
   require(rf::multiplayer_pump_counter::check(game_identity).status==rf::Status::ok,"pump counter identity");
   auto wrong_pump_identity=game_identity;++wrong_pump_identity.age;
   require(rf::multiplayer_pump_counter::check(wrong_pump_identity).status==rf::Status::unsupported_build,"pump counter wrong age");
   auto pump_counter=rf::multiplayer_pump_counter::hooks_at(game_base);
   game_image[pump_counter[0].rva]^=1;bool pump_rejected=false;
   try {rf::HookManager check(game_image,game_identity.image_size);check.validate(pump_counter);}catch(const std::exception&){pump_rejected=true;}
   game_image[pump_counter[0].rva]^=1;require(pump_rejected,"pump counter wrong bytes");
   // Every signature and activation boundary, terminal failure, then success.
   for(unsigned mode=0;mode<2*net_hook_count+2;++mode){
    bool rejected=false;
    if(mode<net_hook_count)net_image.get()[capacity[mode].rva]^=1;
    try{
     rf::multiplayer_update_completion::Binding binding;binding.prepare(static_cast<std::uint32_t>(base));
     rf::multiplayer_rejoin_guard::Binding rejoin_binding;rejoin_binding.prepare(base);
     auto full=requests;full.insert(full.end(),saved.begin(),saved.end());full.insert(full.end(),routing.begin(),routing.end());
     full.insert(full.end(),join_failure.begin(),join_failure.end());full.insert(full.end(),rejoin.begin(),rejoin.end());
     auto update_hooks=binding.hooks();full.insert(full.end(),update_hooks.begin(),update_hooks.end());full.insert(full.end(),endpoints.begin(),endpoints.end());
     compose_update(full);
     rf::HookManager game_transaction(game_image,game_identity.image_size),proxy_transaction(image,identity.image_size),net_transaction(net_image.get(),net_identity.image_size);
     auto all_game=diagnostics;for(const auto& group:{game_start,initialization,descriptions,ready_guard,publication,pump_counter})all_game.insert(all_game.end(),group.begin(),group.end());
     game_transaction.validate(all_game);proxy_transaction.validate(full);net_transaction.validate(capacity);
     game_transaction.install("game",all_game);proxy_transaction.install("proxy",full);
     if(mode>=net_hook_count && mode<2*net_hook_count)net_transaction.install_test_failure("net",capacity,mode-net_hook_count);
     else net_transaction.install("net",capacity);
     if(mode==2*net_hook_count)throw std::runtime_error("failure after third module activation");
     require(game_transaction.count()==40&&proxy_transaction.count()==108&&net_transaction.count()==net_hook_count,"three-module activation count");
    }catch(const std::exception&){rejected=true;}
    if(mode<net_hook_count)net_image.get()[capacity[mode].rva]^=1;
    require(rejected==(mode!=2*net_hook_count+1),"three-module transaction result");
    feature_restored();
    for(const auto& h:pump_counter){require(!memcmp(game_image+h.rva,h.expected.data(),h.expected.size()),"pump bytes survived rollback");require(!*h.original_out,"pump trampoline survived rollback");}
    for(const auto& h:publication)require(!memcmp(game_image+h.rva,h.expected.data(),h.expected.size()),"publication bytes survived rollback");
    for(const auto& h:capacity)require(!memcmp(net_image.get()+h.rva,h.expected.data(),h.expected.size()),"NetLib bytes survived rollback");
    for(const auto& h:capacity)if(h.original_out)require(*h.original_out==nullptr,"NetLib trampoline survived rollback");
   }
   std::cout<<"PASS three-module transaction: 25 NetLib signature refusals, 25 activation failures, terminal failure and successful retry; 40 EXE/108 proxy/25 NetLib hooks restored (plus separate Apply hook in package), timeout and cache trampolines cleared. No game code executed.\n";


   auto sdk_file=rf::read_file(std::filesystem::path(argv[1]).parent_path()/L"PlayFabMultiplayerWin.dll");
   auto sdk_identity=rf::inspect_pe(sdk_file);sdk_identity.sha256=rf::sha256(sdk_file);
   require(rf::multiplayer_handle_uniqueness::supported(sdk_identity),"PlayFab identity");
   auto sdk_dos=reinterpret_cast<const IMAGE_DOS_HEADER*>(sdk_file.data());
   auto sdk_pe=reinterpret_cast<const IMAGE_NT_HEADERS32*>(sdk_file.data()+sdk_dos->e_lfanew);
   std::unique_ptr<unsigned char,decltype(release_image)> sdk_image(
    static_cast<unsigned char*>(VirtualAlloc(nullptr,sdk_identity.image_size,MEM_RESERVE|MEM_COMMIT,PAGE_EXECUTE_READWRITE)),release_image);
   require(bool(sdk_image),"PlayFab allocation");
   memcpy(sdk_image.get(),sdk_file.data(),sdk_pe->OptionalHeader.SizeOfHeaders);
   auto sdk_sections=IMAGE_FIRST_SECTION(sdk_pe);
   for(unsigned i=0;i<sdk_pe->FileHeader.NumberOfSections;++i)
    memcpy(sdk_image.get()+sdk_sections[i].VirtualAddress,sdk_file.data()+sdk_sections[i].PointerToRawData,sdk_sections[i].SizeOfRawData);
   auto sdk_reloc=sdk_pe->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_BASERELOC];
   auto sdk_delta=static_cast<DWORD>(reinterpret_cast<std::uintptr_t>(sdk_image.get())-sdk_pe->OptionalHeader.ImageBase);
   for(DWORD pos=sdk_reloc.VirtualAddress;pos<sdk_reloc.VirtualAddress+sdk_reloc.Size;){
    auto block=reinterpret_cast<IMAGE_BASE_RELOCATION*>(sdk_image.get()+pos);require(block->SizeOfBlock>=sizeof(*block),"PlayFab relocation block");
    auto entries=reinterpret_cast<WORD*>(block+1);
    for(unsigned i=0;i<(block->SizeOfBlock-sizeof(*block))/2;++i){
     auto type=entries[i]>>12;require(type==IMAGE_REL_BASED_ABSOLUTE||type==IMAGE_REL_BASED_HIGHLOW,"PlayFab relocation type");
     if(type==IMAGE_REL_BASED_HIGHLOW)*reinterpret_cast<DWORD*>(sdk_image.get()+block->VirtualAddress+(entries[i]&0xfff))+=sdk_delta;
    }
    pos+=block->SizeOfBlock;
   }
   reject_identity(sdk_identity,rf::multiplayer_handle_uniqueness::supported);
   auto unique=rf::multiplayer_handle_uniqueness::producer_hooks_at(reinterpret_cast<std::uintptr_t>(sdk_image.get()));
   auto registration=rf::multiplayer_handle_uniqueness::hooks_at(reinterpret_cast<std::uintptr_t>(sdk_image.get()));
   unique.insert(unique.end(),registration.begin(),registration.end());require(unique.size()==6,"complete collision bundle");
   for(const auto& h:unique){sdk_image.get()[h.rva]^=1;bool refused=false;try{rf::HookManager probe(sdk_image.get(),sdk_identity.image_size);probe.validate(unique);}catch(const std::exception&){refused=true;}sdk_image.get()[h.rva]^=1;require(refused,"changed collision site refused");}
   // Candidate search bundle replaces the standalone failure exit, avoiding duplicate hooks.
   auto recovery=rf::multiplayer_search_recovery::hooks_at(base);
   require(recovery.size()==2,"search recovery includes failure dependency");
   auto logging=rf::multiplayer_log_capacity::hooks_at(reinterpret_cast<std::uintptr_t>(net_image.get()));
   auto with_log=capacity;with_log.insert(with_log.end(),logging.begin(),logging.end());
   std::vector<rf::HookRequest> admission,create_entry;
   {
    static unsigned order=0;
    auto first=+[](safetyhook::Context& c){require(order==0&&c.eax==0x1234,"update consumer context/order");order=1;};
    auto second=+[](safetyhook::Context& c){require(order==1&&c.eax==0x1234,"admission consumer context/order");order=2;};
    const std::vector<std::uint8_t> bytes{0x8b,0xf8,0x85,0xff,0x0f,0x89,0x11,0x01,0,0};
    std::vector<rf::HookRequest> pair{{"update_join_return",0x3313c,bytes,rf::HookKind::mid_hook,reinterpret_cast<void*>(first)},{"admission_join_accepted",0x3313c,bytes,rf::HookKind::mid_hook,reinterpret_cast<void*>(second)}};
    auto bad=pair;bad[1].rva++;bool refused=false;try{rf::multiplayer_lobby_admission::compose_join_return_hooks(bad);}catch(const std::exception&){refused=true;}require(refused&&bad.size()==2,"invalid composition rejected before mutation");
    rf::multiplayer_lobby_admission::compose_join_return_hooks(pair);require(pair.size()==1,"one composed Join site");safetyhook::Context context{};context.eax=0x1234;
    reinterpret_cast<safetyhook::MidHookFn>(pair[0].destination)(context);require(order==2&&context.eax==0x1234,"both consumers preserve context");
   }
   std::vector<rf::HookRequest> receive_protocol,receive_dto,receive_routing,sender,update_entry;
   for(unsigned mode=0;mode<174;++mode){
    bool rejected=false;
    try{
     rf::multiplayer_lobby_admission::Binding admission_binding;
     admission_binding.prepare(base,
       reinterpret_cast<rf::multiplayer_creation_attempt::LeaveLobby>(sdk_image.get()+0x15640),
       reinterpret_cast<rf::multiplayer_creation_attempt::ClearLobby>(base+0x372f0));
     admission=admission_binding.hooks();require(admission.size()==8,"production admission hook count");
     rf::multiplayer_update_completion::Binding binding;binding.prepare(static_cast<std::uint32_t>(base));
     rf::multiplayer_rejoin_guard::Binding rejoin_binding;rejoin_binding.prepare(base);
     auto full=requests;for(const auto& group:{saved,routing,join_failure,rejoin})full.insert(full.end(),group.begin(),group.end());
     auto update_hooks=binding.hooks();full.insert(full.end(),update_hooks.begin(),update_hooks.end());full.insert(full.end(),endpoints.begin(),endpoints.end());
     compose_update(full);
     auto standalone=std::find_if(full.begin(),full.end(),[](const auto& h){return h.name=="search_failure_return";});
     require(standalone!=full.end(),"existing search failure hook");full.erase(standalone);
     full.insert(full.end(),recovery.begin(),recovery.end());full.insert(full.end(),admission.begin(),admission.end());rf::multiplayer_lobby_admission::compose_join_return_hooks(full);create_entry=rf::multiplayer_text_codec::create_entry_hooks_at(base);full.insert(full.end(),create_entry.begin(),create_entry.end());require(full.size()==119,"search and admission bundle composed count");
     // The marked receiver owns the shared array/move sites; install them once.
     std::erase_if(full,[](const auto& h){return h.name.starts_with("receiver_array_");});
     receive_protocol=rf::multiplayer_text_codec::cache_protocol_hooks_at(base);
     receive_dto=rf::multiplayer_text_codec::dto_unicode_hooks_at(base);
     receive_routing=rf::multiplayer_text_codec::routed_receiver_hooks_at(base);
     for(const auto& group:{receive_protocol,receive_dto,receive_routing})full.insert(full.end(),group.begin(),group.end());
     require(full.size()==131,"candidate receive bundle composed count");
     sender=rf::multiplayer_text_codec::sender_hooks_at(base);full.insert(full.end(),sender.begin(),sender.end());require(full.size()==135,"candidate send/receive count");
     update_entry=rf::multiplayer_text_codec::update_entry_hooks_at(base);full.insert(full.end(),update_entry.begin(),update_entry.end());require(full.size()==140,"transport recovery bundle count");
     rf::HookManager game_transaction(game_image,game_identity.image_size),proxy_transaction(image,identity.image_size),net_transaction(net_image.get(),net_identity.image_size),sdk_transaction(sdk_image.get(),sdk_identity.image_size);
     if(mode==0){
      auto duplicate=full;duplicate.push_back(recovery.front());bool refused=false;
      try{proxy_transaction.validate(duplicate);}catch(const std::exception&){refused=true;}
      require(refused,"duplicate search failure installation refused");
      image[0x38680]^=1;bool changed=false;
      try{proxy_transaction.validate(full);}catch(const std::exception&){changed=true;}
      image[0x38680]^=1;require(changed,"changed search completion refused");
     }
     auto all_game=diagnostics;for(const auto& group:{game_start,initialization,descriptions,ready_guard,publication,pump_counter})all_game.insert(all_game.end(),group.begin(),group.end());
     game_transaction.validate(all_game);proxy_transaction.validate(full);net_transaction.validate(with_log);sdk_transaction.validate(unique);
     game_transaction.install("game",all_game);
     if(mode<140)proxy_transaction.install_test_failure("proxy",full,mode);
     else proxy_transaction.install("proxy",full);
     if(mode>=140&&mode<166)net_transaction.install_test_failure("net",with_log,mode-140);
     else net_transaction.install("net",with_log);
     if(mode>=166&&mode<172)sdk_transaction.install_test_failure("sdk",unique,mode-166);else sdk_transaction.install("sdk",unique);
     if(mode==172)throw std::runtime_error("failure after four-module activation");
     require(game_transaction.count()==40&&proxy_transaction.count()==140&&net_transaction.count()==26&&sdk_transaction.count()==6,"four-module activation");
    }catch(const std::exception& e){rejected=true;if(mode==173)std::cerr<<"Admission bundle final activation: "<<e.what()<<"\n";}
    require(rejected==(mode!=173),"search bundle injected failure result");
    feature_restored();
    auto check_group=[&](unsigned char* module,const std::vector<rf::HookRequest>& group){
     for(const auto& h:group){require(!memcmp(module+h.rva,h.expected.data(),h.expected.size()),"search transaction bytes restored");if(h.original_out)require(!*h.original_out,"search transaction trampoline cleared");}
    };
    check_group(image,update_entry);check_group(image,sender);check_group(image,receive_protocol);check_group(image,receive_dto);check_group(image,receive_routing);check_group(image,admission);check_group(image,create_entry);check_group(sdk_image.get(),unique);check_group(image,recovery);check_group(net_image.get(),with_log);check_group(game_image,pump_counter);check_group(game_image,publication);
   }
   std::cout<<"PASS four-module coexistence: 40 EXE/140 proxy/26 NetLib/6 PlayFab hooks including candidate marked send/receive groups, Create pre-submit and production admission Binding with shared Join return; all140 proxy,26 NetLib and6 PlayFab activation failures, terminal failure and successful retry restore bytes/trampolines; six changed PlayFab sites and duplicate dependency refused. No game code executed.\n";

  }
  VirtualFree(image,0,MEM_RELEASE);image=nullptr;
  VirtualFree(game_image,0,MEM_RELEASE);game_image=nullptr;
  std::cout<<"PASS identity-gated 26-hook lifecycle bundle: all 26 byte mismatches rejected, all 26 activation boundaries rolled back, complete install/remove restores bytes and receivers. Combined 33-hook lifecycle/diagnostic/member-batch/member-removal/context-retention/session-failure/owner-guard installation succeeds. Private relocated DLL image; no game/SDK function executed.\n";
  std::cout<<"PASS additional start protection: combined 46-hook proxy set, all 46 activation failure boundaries rolled back, 13 new byte mismatches rejected; original pointers and bytes restored. No original code executed.\n";
  return 0;
 }catch(const std::exception& e){if(image)VirtualFree(image,0,MEM_RELEASE);if(game_image)VirtualFree(game_image,0,MEM_RELEASE);std::cerr<<e.what()<<'\n';return 1;}
}
