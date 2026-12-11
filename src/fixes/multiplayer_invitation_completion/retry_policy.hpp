#pragma once
#include "fixes/multiplayer_update_completion/policy.hpp"
#include <set>
#include <limits>
namespace rf::multiplayer_invitation_completion {
// Thread-confined decision state for ONE lobby epoch. No game/SDK calls.
// Request IDs are monotonically increasing logical IDs, never native addresses.
class RetryPolicy {
public:
 enum class Stage {sdk_terminal,immediate_rejection,pre_submit_cancel,proxy_timeout};
 struct Limits {unsigned attempts;std::uint64_t initial_delay,max_delay;};
 RetryPolicy(std::shared_ptr<const multiplayer_update_completion::Epoch> epoch,Limits limits)
  :epoch_(std::move(epoch)),limits_(limits){
  if(!epoch_||!limits.attempts||!limits.initial_delay||limits.max_delay<limits.initial_delay)
   throw std::invalid_argument("invalid invitation retry limits");
 }
 void registered(std::uint64_t id){
  if(!epoch_->active()||!id||id<=latest_)throw std::logic_error("invalid invitation request sequence");
  pending_.insert(id);latest_=id;due_.reset();
 }
 void finished(std::uint64_t id,Stage stage,std::int32_t result,std::uint64_t now){
  if(stage==Stage::proxy_timeout)return; // SDK may still be executing.
  if(!pending_.erase(id)||id!=latest_)return;
  due_.reset();
  if(!epoch_->active())return;
  if(result>=0){used_=0;return;}
  if(stage==Stage::pre_submit_cancel||!retryable(result)||used_>=limits_.attempts)return;
  auto delay=limits_.initial_delay;
  for(unsigned i=0;i<used_&&delay<limits_.max_delay;++i)
   delay=delay>limits_.max_delay/2?limits_.max_delay:delay*2;
  if(now>std::numeric_limits<std::uint64_t>::max()-delay)return;
  due_=now+delay;
 }
 // Call only with a fresh native snapshot. Claim grants one rearm opportunity;
 // the integration must recheck epoch/ownership and retain dirty on failed guards.
 bool claim(std::uint64_t now,bool native_busy,bool native_dirty){
  if(!epoch_->active()){due_.reset();return false;}
  if(native_dirty){due_.reset();return false;} // Native latest intent already queued.
  if(!due_||now<*due_||native_busy||!pending_.empty())return false;
  due_.reset();++used_;return true;
 }
 bool ready(std::uint64_t now)const noexcept{return epoch_->active()&&due_&&now>=*due_&&pending_.empty();}
 unsigned used()const noexcept{return used_;}
 std::size_t outstanding()const noexcept{return pending_.size();}
 static bool retryable(std::int32_t result)noexcept{
  switch(static_cast<std::uint32_t>(result)){
   case 0x80190198:case 0x801901ad:case 0x801901f4:
   case 0x801901f6:case 0x801901f7:case 0x801901f8:return true;
   default:return false;
  }
 }
private:
 std::shared_ptr<const multiplayer_update_completion::Epoch> epoch_;Limits limits_;
 std::set<std::uint64_t> pending_;std::uint64_t latest_{};
 std::optional<std::uint64_t> due_;unsigned used_{};
};
}
