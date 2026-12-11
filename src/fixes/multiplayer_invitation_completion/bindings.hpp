#pragma once
#include "native_registration.hpp"
#include "native_event.hpp"
#include "fixes/multiplayer_update_completion/policy.hpp"
#include <map>
#include <thread>
namespace rf::multiplayer_invitation_completion {
// Metadata only. No native dereferences, ownership, writes, retries or callbacks.
// Caller serializes through the existing lifetime observer's thread/health gate.
class Bindings {
 using Epoch=multiplayer_update_completion::Epoch;
 struct Entry {Registration identity;std::shared_ptr<const Epoch> epoch;};
 std::map<std::uintptr_t,Entry> entries_;
 const std::thread::id thread_=std::this_thread::get_id();
 void check_thread()const{if(thread_!=std::this_thread::get_id())throw std::logic_error("invitation bindings foreign thread");}
public:
 enum class Outcome {unknown,mismatch,stale,accepted};
 bool bind(Registration r,std::shared_ptr<const Epoch> epoch){
  check_thread();
  if(!r.proxy||!r.token||!r.handle||!epoch||!epoch->active())return false;
  return entries_.emplace(r.token,Entry{r,std::move(epoch)}).second;
 }
 // Rejection has not transferred ownership to the SDK. Removal is identity-only.
 bool cancel(std::uintptr_t proxy,std::uintptr_t token){
  check_thread();auto i=entries_.find(token);
  if(i==entries_.end()||i->second.identity.proxy!=proxy)return false;
  entries_.erase(i);return true;
 }
 Outcome consume(TerminalEvent event){
  check_thread();auto i=entries_.find(event.token);
  if(i==entries_.end())return Outcome::unknown;
  if(i->second.identity.proxy!=event.proxy||i->second.identity.handle!=event.handle)return Outcome::mismatch;
  const bool active=i->second.epoch->active();
  // Remove before any caller action: duplicates cannot trigger another decision.
  entries_.erase(i);return active?Outcome::accepted:Outcome::stale;
 }
 // Metadata may outlive the native timeout. Only an invalidated lobby lifetime
 // proves this request can no longer authorize recovery in the current lobby.
 std::size_t discard_retired(){
  check_thread();return std::erase_if(entries_,[](const auto& item){return !item.second.epoch->active();});
 }
 std::size_t size()const{check_thread();return entries_.size();}
};
}
