#pragma once
#include "retry_policy.hpp"
#include "native_registration.hpp"
#include <map>
namespace rf::multiplayer_invitation_completion {
// Called only within Observer's thread/health guard. Owns metadata, never SDK data.
class RetryController {
 using Epoch=multiplayer_update_completion::Epoch;
 struct Lobby {
  std::shared_ptr<const Epoch> epoch;std::uintptr_t handle;RetryPolicy policy;
  std::uint64_t next{};std::map<std::uintptr_t,std::uint64_t> requests;
  Lobby(std::shared_ptr<const Epoch> e,std::uintptr_t h,RetryPolicy::Limits l):epoch(e),handle(h),policy(std::move(e),l){}
 };
public:
 using Clock=std::uint64_t(*)();
 RetryController(RetryPolicy::Limits limits,Clock clock):limits_(limits),clock_(clock){if(!clock)throw std::invalid_argument("missing retry clock");}
 void registered(Registration r,std::shared_ptr<const Epoch> epoch){
  discard_retired();auto i=lobbies_.find(r.proxy);
  if(i==lobbies_.end())i=lobbies_.try_emplace(r.proxy,epoch,r.handle,limits_).first;
  auto& l=i->second;
  if(l.epoch!=epoch||l.handle!=r.handle||l.next==UINT64_MAX||l.requests.contains(r.token))throw std::logic_error("retry registration identity conflict");
  auto id=++l.next;l.requests.emplace(r.token,id);l.policy.registered(id);
 }
 void finished(std::uintptr_t proxy,std::uintptr_t token,RetryPolicy::Stage stage,std::int32_t result){
  auto i=lobbies_.find(proxy);if(i==lobbies_.end())return;
  auto& l=i->second;auto request=l.requests.find(token);if(request==l.requests.end())return;
  const auto id=request->second;
  if(stage!=RetryPolicy::Stage::proxy_timeout)l.requests.erase(request);
  l.policy.finished(id,stage,result,clock_());
 }
 bool claim(std::uintptr_t proxy,std::shared_ptr<const Epoch> epoch,std::uintptr_t handle,bool busy,bool dirty){
  auto i=lobbies_.find(proxy);
  if(i==lobbies_.end()||i->second.epoch!=epoch||i->second.handle!=handle)return false;
  return i->second.policy.claim(clock_(),busy,dirty);
 }
 bool ready(std::uintptr_t proxy,std::shared_ptr<const Epoch> epoch,std::uintptr_t handle){
  auto i=lobbies_.find(proxy);
  return i!=lobbies_.end()&&i->second.epoch==epoch&&i->second.handle==handle&&i->second.policy.ready(clock_());
 }
 void discard_retired(){std::erase_if(lobbies_,[](const auto& item){return !item.second.epoch->active();});}
private:
 RetryPolicy::Limits limits_;Clock clock_;std::map<std::uintptr_t,Lobby> lobbies_;
};
}
