#include "fixes/multiplayer_callback_lifetime/module.hpp"
#include "callback_context_fixture.hpp"
#include <windows.h>
#include <cstdio>
#include <cstring>
using byte=unsigned char;
byte* image;void* expected_context;void* expected_callback;unsigned calls,destroys,deletes,guards,storage;bool fail;
template<class T>T& at(void* p,unsigned o){return *reinterpret_cast<T*>(static_cast<byte*>(p)+o);}
void check(bool b,int line){if(!b){std::printf("FAIL line %d\n",line);ExitProcess(2);}}
#define require(x) check(!!(x),__LINE__)
void jump(unsigned r,void* t){image[r]=0xe9;at<unsigned>(image,r+1)=unsigned(reinterpret_cast<uintptr_t>(t)-reinterpret_cast<uintptr_t>(image+r+5));}
void __fastcall callback(void* p,void*,void* event,void* result){require(p==expected_callback&&at<unsigned>(event,0)==123&&at<unsigned>(result,0)==0x40200);++calls;if(fail)throw 177;}
void __fastcall destroy(void* p,void*,unsigned heap){require(p==expected_callback&&heap==unsigned(storage==1));++destroys;}
void __cdecl release(void* p,unsigned n){require(p==expected_context&&n==0x38&&at<void*>(p,0x24)==nullptr);++deletes;}
struct Guard {~Guard(){++guards;}};
__declspec(noinline) void call_site(void* entry,void* context,void* target){Guard g;reinterpret_cast<void(__fastcall*)(void*,void*,unsigned,unsigned)>(entry)(target,context,123,0x40200);}
int main(){
 SetErrorMode(SEM_FAILCRITICALERRORS|SEM_NOGPFAULTERRORBOX);setvbuf(stdout,nullptr,_IONBF,0);
 image=static_cast<byte*>(VirtualAlloc(nullptr,0xc0000,MEM_RESERVE|MEM_COMMIT,PAGE_EXECUTE_READWRITE));require(image);
 for(auto& s:segments)std::memcpy(image+s.rva,s.bytes.data(),s.bytes.size());
 for(auto r:relocs)at<unsigned>(image,r)+=unsigned(reinterpret_cast<uintptr_t>(image)-0x10000000);
 jump(0x864c6,reinterpret_cast<void*>(release));
 auto hooks=rf::multiplayer_callback_lifetime::hooks_at(reinterpret_cast<uintptr_t>(image));
 void* entries[2]{};
 for(unsigned site=0;site<2;++site){
  const byte event_offset=site?0xd0:0xcc,result_offset=site?0xe8:0xd0;
  // Synthetic frame matches the original locals/registers at each real hook site.
  std::vector<byte> code={0x55,0x8b,0xec,0x83,0xec,0x40,0x56,0x8b,0xf2,0x89,0x55,0xc8,0x8b,0x45,0x08,0x89,0x45,event_offset,0x8b,0x45,0x0c,0x89,0x45,result_offset,0x8d,0x55,result_offset,0x8b,0x01};
  auto r=hooks[site].rva;entries[site]=image+r-code.size();std::memcpy(entries[site],code.data(),code.size());
  std::memcpy(image+r,hooks[site].expected.data(),hooks[site].expected.size());
  const byte tail[]={0x5e,0x8b,0xe5,0x5d,0xc2,0x08,0};std::memcpy(image+r+8,tail,sizeof tail);
 }
 rf::HookManager manager(image,0xc0000);manager.install("callback_lifetime",hooks);
 unsigned cases=0;
 for(unsigned site=0;site<2;++site)for(unsigned tag=0;tag<16;++tag)for(storage=0;storage<2;++storage)for(unsigned throws=0;throws<2;++throws){
  byte context[0x38]{},external[4]{};void* vtable[5]{};vtable[2]=reinterpret_cast<void*>(callback);vtable[4]=reinterpret_cast<void*>(destroy);
  expected_context=context;expected_callback=storage?static_cast<void*>(external):static_cast<void*>(context);
  at<void*>(expected_callback,0)=vtable;at<void*>(context,0x24)=expected_callback;context[0x28]=static_cast<byte>(tag);
  calls=destroys=deletes=guards=0;fail=throws!=0;int caught=0;
  try{call_site(entries[site],context,expected_callback);}catch(int n){caught=n;}
  require(calls==1&&guards==1&&caught==(fail?177:0));
  require(destroys==unsigned(fail)&&deletes==unsigned(fail));
  require(at<void*>(context,0x24)==(fail?nullptr:expected_callback));++cases;
 }
 manager.remove("callback_lifetime");for(auto& h:hooks)require(std::memcmp(image+h.rva,h.expected.data(),h.expected.size())==0);
 VirtualFree(image,0,MEM_RELEASE);
 std::printf("PASS %u actual hook cases: both sites, 16 variants, inline/heap, normal/throw; exception preserved, cleanup once, caller guard and bytes restored.\n",cases);
 std::puts("LIMIT synthetic caller frame; original variant destructor with validating virtual-destructor adapter; native Update EH integration pending.");
}
