#include "fixes/multiplayer_lobby_admission/leave_native.hpp"
#include <cstring>
#include <iostream>
#include <stdexcept>
#include <thread>
using namespace rf::multiplayer_lobby_admission;
using namespace rf::multiplayer_creation_attempt;
bool abi_bad;unsigned calls;std::int32_t response;bool throws;
const EntityKey* expected_key;void* expected_context;
void check(bool ok){if(!ok)throw std::runtime_error("native leave observation assertion");}
std::int32_t __stdcall api(std::uintptr_t handle,const EntityKey* key,void* context){
 ++calls;check(handle==0x2345&&key==expected_key&&context==expected_context);
 if(throws)throw 719;return response;
}
// Reproduce the original stack at the replaced indirect call, including EBX proxy.
__declspec(naked) std::int32_t __cdecl call_site(void*,std::uintptr_t,std::uintptr_t,const EntityKey*,void*){__asm {
 push ebp
 mov ebp,esp
 push ebx
 push esi
 push edi
 mov ebx,[ebp+0ch]
 mov esi,12345678h
 mov edi,76543210h
 push offset resumed
 push dword ptr[ebp+18h]
 push dword ptr[ebp+14h]
 push dword ptr[ebp+10h]
 mov edx,[ebp+8]
 jmp edx
 resumed:
 cmp ebx,[ebp+0ch]
 jne bad
 cmp esi,12345678h
 jne bad
 cmp edi,76543210h
 je done
 bad:
 mov byte ptr[abi_bad],1
 done:
 pop edi
 pop esi
 pop ebx
 mov esp,ebp
 pop ebp
 ret
}}
int main(){
 SetErrorMode(SEM_FAILCRITICALERRORS|SEM_NOGPFAULTERRORBOX);
 auto base=(unsigned char*)VirtualAlloc(nullptr,0xa0000,MEM_RESERVE|MEM_COMMIT,PAGE_EXECUTE_READWRITE);check(base!=nullptr);
 *reinterpret_cast<LeaveScope::Api*>(base+0x981bc)=api;
 auto requests=leave_hooks_at(reinterpret_cast<std::uintptr_t>(base));check(requests.size()==1);
 std::memcpy(base+0x32b73,requests[0].expected.data(),6);base[0x32b79]=0xc3;
 FlushInstructionCache(GetCurrentProcess(),base,0xa0000);
 rf::HookManager manager(base,0xa0000);manager.install("leave_observation",requests);
 CallbackRegistry registry;auto id=registry.begin(1,0x1000);check(id->bind_handle(0x2345));auto newer=registry.begin(2,0x1000);check(newer->bind_handle(0x2345));
 EntityKey key{"player","type"};expected_key=&key;expected_context=reinterpret_cast<void*>(0x777);
 auto call=[&]{return call_site(base+0x32b73,0x12c8,0x2345,&key,expected_context);};
 unsigned cases=0;
 for(auto result:{0,0x40200,-1}){
  response=result;calls=0;check(call()==result&&calls==1&&!abi_bad);++cases;
  LeaveScope scope(id,key);calls=0;check(call()==result&&calls==1&&!abi_bad);
  check(scope.state()==(result<0?LeaveObservation::State::rejected:LeaveObservation::State::accepted));check(!scope.claim_fallback(id));++cases;
 }
 {LeaveScope outer(id,key);{LeaveScope inner(id,key);response=0;check(call()==0);check(inner.state()==LeaveObservation::State::accepted);}check(outer.state()==LeaveObservation::State::accepted);++cases;}
 {LeaveScope outer(id,key);{LeaveScope inner(newer,key);check(call()==0);}check(outer.state()==LeaveObservation::State::none&&!outer.claim_fallback(newer));++cases;}
 {LeaveScope outer(id,key);throws=true;int caught=0;try{LeaveScope::dispatch(api,0x12c8,0x2345,&key,expected_context);}catch(int v){caught=v;}throws=false;check(caught==719&&outer.state()==LeaveObservation::State::unknown&&!outer.claim_fallback(id));++cases;}
 // Scope unwinding restores the previous thread-local observer.
 {LeaveScope outer(id,key);try{LeaveScope inner(newer,key);throw 720;}catch(int){}check(call()==0&&outer.state()==LeaveObservation::State::accepted);++cases;}
 // Match member values, not borrowed event pointers; null means all local members.
 EntityKey alternate[]{ {"other","type"},{"player","other"},{"player","type"},{nullptr,"type"} };
 for(unsigned variant=0;variant<5;++variant){
  LeaveScope scope(id,key);auto selected=variant==4?nullptr:&alternate[variant];expected_key=selected;calls=0;response=0;
  check(call_site(base+0x32b73,0x12c8,0x2345,selected,expected_context)==0&&calls==1&&!abi_bad);
  bool matches=variant==2||variant==4;
  check(scope.state()==(matches?LeaveObservation::State::accepted:LeaveObservation::State::none));
  check(scope.claim_fallback(id)==!matches);++cases;
 }
 expected_key=&key;
 {char member_id[]="player",member_type[]="type";EntityKey captured{member_id,member_type};LeaveScope scope(id,captured);
  std::memset(member_id,'x',6);std::memset(member_type,'x',4);check(call()==0&&scope.state()==LeaveObservation::State::accepted);++cases;}
 {LeaveScope outer(id,key);bool caught=false;try{EntityKey invalid{nullptr,"type"};LeaveScope inner(newer,invalid);}catch(const std::invalid_argument&){caught=true;}
  check(caught&&call()==0&&outer.state()==LeaveObservation::State::accepted);++cases;}
 // Retirement never dereferences service storage and reaches other dispatch threads.
 {LeaveScope scope(id,key);LeaveScope::retire_service(0x9999);check(scope.claim_fallback(id));++cases;}
 {LeaveScope outer(id,key);LeaveScope inner(id,key);LeaveScope::retire_service(id->service);check(!outer.claim_fallback(id)&&!inner.claim_fallback(id));++cases;}
 {LeaveScope scope(id,key);std::thread closer([&]{LeaveScope::retire_service(id->service);});closer.join();check(!scope.claim_fallback(id));++cases;}
 {LeaveScope old(id,key);LeaveScope::retire_service(id->service);{LeaveScope fresh(newer,key);check(fresh.claim_fallback(newer));}check(!old.claim_fallback(id));++cases;}
 {LeaveScope scope(id,key);LeaveScope::retire_service(id->service);expected_key=&key;response=0;calls=0;check(call()==0&&calls==1&&!scope.claim_fallback(id));++cases;}
 manager.remove("leave_observation");check(VirtualFree(base,0,MEM_RELEASE)!=0);
 std::cout<<"PASS "<<cases<<" native submission adapter/scope cases; installed hook, argument identity, return/stack/register preservation, nested generations and C++ dispatch exceptions; no SDK/game\n";
}
