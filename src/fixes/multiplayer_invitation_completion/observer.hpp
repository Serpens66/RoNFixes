#pragma once
#include "bindings.hpp"
#include "retry_controller.hpp"
#include "native_rearm.hpp"
#include "fixes/multiplayer_update_completion/observer.hpp"
namespace rf::multiplayer_invitation_completion {
// Candidate observer. Sink runs after binding consumption and must not reenter
// the game. Only explicit rearm() can set the verified native dirty flag.
class Observer final:public RegistrationObserver,public EventObserver {
public:
 using Sink=void(*)(TerminalEvent) noexcept;
 Observer(multiplayer_update_completion::Observer& lifetime,std::size_t capacity,Sink sink,RetryController* retry=nullptr)
  :lifetime_(lifetime),capacity_(capacity),sink_(sink),thread_(GetCurrentThreadId()),retry_(retry){
  if(!capacity||!sink)throw std::invalid_argument("missing invitation observer services");
 }
 bool healthy()const noexcept{return healthy_.load()&&lifetime_.healthy();}
 void registered(Registration r)noexcept override{
  guard("registered",[&]{
   bindings_.discard_retired();
   auto epoch=lifetime_.epoch(static_cast<std::uint32_t>(r.proxy),r.handle);
   if(!epoch||bindings_.size()>=capacity_||!bindings_.bind(r,epoch))
    throw std::logic_error("invitation registration not safely bound");
   if(retry_)retry_->registered(r,std::move(epoch));
  });
 }
 void rejected(Registration r,std::int32_t result)noexcept override{
  guard("rejected",[&]{
   if(result>=0||!bindings_.cancel(r.proxy,r.token))throw std::logic_error("unknown invitation rejection");
   if(retry_)retry_->finished(r.proxy,r.token,RetryPolicy::Stage::immediate_rejection,result);
  });
 }
 void cancelled(std::uintptr_t dispatcher,std::uintptr_t token,std::int32_t result)noexcept{
  guard("cancelled",[&]{
   if(dispatcher<0x30||result>=0)throw std::logic_error("invalid pre-submit cancellation");
   // Codec reports ordinary updates too; unknown identities are intentionally ignored.
   if(bindings_.cancel(dispatcher-0x30,token)&&retry_)retry_->finished(dispatcher-0x30,token,RetryPolicy::Stage::pre_submit_cancel,result);
  });
 }
 void completed(TerminalEvent event)noexcept override{
  guard("completed",[&]{
   auto outcome=bindings_.consume(event);
   if(outcome==Bindings::Outcome::mismatch)throw std::logic_error("invitation terminal identity mismatch");
   if(outcome==Bindings::Outcome::accepted){
    if(retry_)retry_->finished(event.proxy,event.token,RetryPolicy::Stage::sdk_terminal,event.result);
    sink_(event);
   }
  });
 }
 std::size_t discard_retired()noexcept{
  std::size_t n=0;guard("retired",[&]{n=bindings_.discard_retired();if(retry_)retry_->discard_retired();});return n;
 }
 // Caller supplies fresh native flags and must perform any rearm immediately
 // with verified host/member guards. This method grants, but does not send.
 bool claim_retry(std::uint32_t proxy,std::uintptr_t handle,bool busy,bool dirty)noexcept{
  bool result=false;guard("retry_claim",[&]{
   auto epoch=lifetime_.epoch(proxy,handle);
   if(retry_&&epoch)result=retry_->claim(proxy,std::move(epoch),handle,busy,dirty);
  });return result;
 }
 // Called from a verified live native pump on its owning thread, immediately
 // before native UpdateInvitation. No SDK/game callback is invoked here.
 bool rearm(std::uint32_t proxy)noexcept{
  bool marked=false;guard("rearm",[&]{
   if(!retry_)return;
   auto handle=NativeRearm::Access::field<std::uint32_t>(proxy,0x46c);
   auto epoch=lifetime_.epoch(proxy,handle);if(!epoch)return;
   if(!retry_->ready(proxy,epoch,handle))return;
   const auto snapshot=NativeRearm::inspect(proxy);
   if(snapshot.handle!=handle)return;
   if(snapshot.dirty){retry_->claim(proxy,epoch,handle,snapshot.busy,true);return;}
   if(snapshot.busy||!snapshot.host||!snapshot.member)return;
   if(!retry_->claim(proxy,epoch,handle,false,false))return;
   if(lifetime_.epoch(proxy,handle)!=epoch)return;
   NativeRearm::mark(proxy,handle);marked=true;
  });return marked;
 }
 std::size_t pending()noexcept{
  std::size_t n=0;guard("pending",[&]{n=bindings_.size();});return n;
 }
private:
 template<class F>void guard(const char* operation,F f)noexcept{
  if(!healthy())return;
  try{
   if(GetCurrentThreadId()!=thread_)throw std::logic_error("invitation observer foreign thread");
   f();
  }catch(...){rf::latch_runtime_failure(healthy_,"invitation_completion",operation);}
 }
 multiplayer_update_completion::Observer& lifetime_;Bindings bindings_;
 const std::size_t capacity_;Sink sink_;const DWORD thread_;
 RetryController* retry_{};
 std::atomic<bool> healthy_{true};
};
}
