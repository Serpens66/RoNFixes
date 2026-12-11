#include "fixes/multiplayer_invitation_completion/retry_policy.hpp"
#include <iostream>
using P=rf::multiplayer_invitation_completion::RetryPolicy;
using E=rf::multiplayer_update_completion::Epoch;
void check(bool v,const char* why){if(!v)throw std::runtime_error(why);}
int main(){try{
 const auto transient=static_cast<std::int32_t>(0x801901f7u);
 for(auto code:{0x80190198u,0x801901adu,0x801901f4u,0x801901f6u,0x801901f7u,0x801901f8u}){
  auto e=std::make_shared<E>();P p(e,{3,10,25});p.registered(1);
  p.finished(1,P::Stage::proxy_timeout,static_cast<std::int32_t>(0x80040201u),0);
  check(p.outstanding()==1&&!p.claim(1000,false,false),"timeout cannot authorize overlap");
  p.finished(1,P::Stage::sdk_terminal,static_cast<std::int32_t>(code),1000);
  check(!p.claim(1009,false,false)&&p.claim(1010,false,false)&&!p.claim(1010,false,false),"final failure grants exactly one delayed claim");
 }
 for(auto code:{0u,0x89236223u,0x80040201u,0x80070057u,0x89236209u,0x8007000eu}){
  auto e=std::make_shared<E>();P p(e,{3,10,25});p.registered(1);
  p.finished(1,P::Stage::sdk_terminal,static_cast<std::int32_t>(code),0);
  check(!p.claim(1000,false,false),"non-whitelisted completion must not retry");
 }
 {auto e=std::make_shared<E>();P p(e,{3,10,25});std::uint64_t now=0;
  for(unsigned i=1;i<=4;++i){p.registered(i);p.finished(i,P::Stage::sdk_terminal,transient,now);
   const unsigned delay=i==1?10:i==2?20:25;
   if(i<=3){check(!p.claim(now+delay-1,false,false),"backoff lower bound");check(p.claim(now+delay,false,false),"bounded retry available");}
   else check(!p.claim(now+1000,false,false),"retry budget exhausted");now+=delay;
  }check(p.used()==3,"budget counted only on claim");}
 {auto e=std::make_shared<E>();P p(e,{3,10,25});p.registered(1);p.registered(2);
  p.finished(2,P::Stage::sdk_terminal,transient,0);
  check(!p.claim(50,false,false),"older active request blocks overlapping retry");
  p.finished(1,P::Stage::sdk_terminal,0,50);check(p.claim(50,false,false),"old success cannot erase latest failure");}
 {auto e=std::make_shared<E>();P p(e,{3,10,25});p.registered(1);p.finished(1,P::Stage::sdk_terminal,transient,0);p.registered(2);
  p.finished(1,P::Stage::sdk_terminal,transient,20);p.finished(2,P::Stage::sdk_terminal,0,20);
  check(!p.claim(100,false,false),"new successful intent supersedes retry and duplicate");}
 {auto e=std::make_shared<E>();P p(e,{3,10,25});p.registered(1);p.finished(1,P::Stage::sdk_terminal,transient,0);
  check(!p.claim(10,true,false)&&p.claim(11,false,false),"native busy postpones claim");}
 {auto e=std::make_shared<E>();P p(e,{3,10,25});p.registered(1);p.finished(1,P::Stage::sdk_terminal,transient,0);
  check(!p.claim(10,false,true)&&!p.claim(11,false,false),"existing dirty intent absorbs retry");}
 {auto e=std::make_shared<E>();P p(e,{3,10,25});p.registered(1);p.finished(1,P::Stage::sdk_terminal,transient,0);e->invalidate();
  check(!p.claim(100,false,false),"retired epoch never retries");}
 {auto e=std::make_shared<E>();P p(e,{3,10,25});p.registered(1);p.finished(1,P::Stage::pre_submit_cancel,transient,0);
  check(!p.claim(100,false,false)&&p.outstanding()==0,"pre-submit cancellation releases without HTTP inference");}
 {auto e=std::make_shared<E>();P p(e,{3,10,25});p.registered(1);p.finished(1,P::Stage::sdk_terminal,transient,UINT64_MAX-5);
  check(!p.claim(UINT64_MAX,false,false),"deadline cannot wrap");}
 std::cout<<"PASS retry policy: six final HTTP codes, timeout isolation, budget/backoff, ordering, supersession, busy/dirty, retirement, cancellation, overflow\n";
 return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
