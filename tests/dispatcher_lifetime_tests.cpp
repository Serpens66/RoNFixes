#include <windows.h>
#include "fixes/multiplayer_context_retention/module.hpp"
#include <cstring>
#include <iostream>
#include <stdexcept>
#include "dispatcher_fixture.hpp"
HANDLE heap;unsigned released,locked,unlocked,expired_frees;bool bad;
void require(bool ok){if(!ok)throw std::runtime_error("dispatcher lifetime proof");}
int __cdecl lock(void*){++locked;return 0;}
int __cdecl unlock(void*){++unlocked;return 0;}
void __cdecl unexpected(int){bad=true;}
void __cdecl release(void* p,unsigned size){if(size==56)++expired_frees;else if(size==12)++released;else bad=true;if(!HeapFree(heap,0,p))bad=true;}
void* timeout_entry;
__declspec(naked) void expire_context(void*,void*) {__asm {
 push ebp
 mov ebp,esp
 push esi
 push edi
 mov edi,[ebp+8]
 mov esi,[ebp+12]
 call timeout_entry
 pop edi
 pop esi
 pop ebp
 ret
}}
void jump(unsigned char* p,void* target){p[0]=0xe9;*reinterpret_cast<unsigned*>(p+1)=static_cast<unsigned>(reinterpret_cast<std::uintptr_t>(target)-reinterpret_cast<std::uintptr_t>(p+5));}
int main(){try{
 heap=HeapCreate(0,0,0);require(heap!=nullptr);
 auto image=static_cast<unsigned char*>(VirtualAlloc(nullptr,0xa0000,MEM_COMMIT|MEM_RESERVE,PAGE_EXECUTE_READWRITE));require(image!=nullptr);auto base=reinterpret_cast<std::uintptr_t>(image);
 memcpy(image+0x39360,pop_body,sizeof(pop_body));memcpy(image+0x39301,timeout_tail,sizeof(timeout_tail));image[0x3930e]=0xc3;timeout_entry=image+0x39301;for(auto r:relocations)*reinterpret_cast<unsigned*>(image+r)+=static_cast<unsigned>(base-0x10000000);
 *reinterpret_cast<void**>(image+0x98058)=reinterpret_cast<void*>(lock);*reinterpret_cast<void**>(image+0x98054)=reinterpret_cast<void*>(unlock);*reinterpret_cast<void**>(image+0x9805c)=reinterpret_cast<void*>(unexpected);jump(image+0x864c6,reinterpret_cast<void*>(release));
 auto pop=reinterpret_cast<void*(__thiscall*)(void*,void*)>(image+0x39360);
 // An actual freed 0x38-byte allocation, the same size as the native Context.
 auto old=HeapAlloc(heap,0,0x38);require(old!=nullptr);const auto address=reinterpret_cast<std::uintptr_t>(old);std::uintptr_t expired_node[3]{};expire_context(old,expired_node);require(expired_frees==1&&!bad);
 void* current=nullptr;unsigned tries=0;
 for(;tries<1024;++tries){auto p=HeapAlloc(heap,0,0x38);require(p!=nullptr);if(reinterpret_cast<std::uintptr_t>(p)==address){current=p;break;}require(HeapFree(heap,0,p)!=0);}
 if(!current){std::cout<<"INCONCLUSIVE: allocator did not reuse the observed address in 1024 attempts. No native misdelivery claim.\n";HeapDestroy(heap);VirtualFree(image,0,MEM_RELEASE);return 77;}
 memset(current,0,0x38);*reinterpret_cast<unsigned*>(current)=2; // New request generation, invisible to native lookup.
 unsigned char dispatcher[0x38]{};std::uintptr_t head[3]{};auto node=static_cast<std::uintptr_t*>(HeapAlloc(heap,0,12));require(node!=nullptr);
 auto sentinel=reinterpret_cast<std::uintptr_t>(head);head[0]=head[1]=reinterpret_cast<std::uintptr_t>(node);node[0]=node[1]=sentinel;node[2]=reinterpret_cast<std::uintptr_t>(current);
 *reinterpret_cast<std::uintptr_t*>(dispatcher+0x30)=sentinel;*reinterpret_cast<unsigned*>(dispatcher+0x34)=1;
 require(pop(dispatcher,reinterpret_cast<void*>(address+4))==nullptr&&released==0&&*reinterpret_cast<unsigned*>(dispatcher+0x34)==1);
 auto matched=pop(dispatcher,reinterpret_cast<void*>(address));
 require(matched==current&&*static_cast<unsigned*>(matched)==2&&released==1&&*reinterpret_cast<unsigned*>(dispatcher+0x34)==0&&head[0]==sentinel&&head[1]==sentinel);
 require(pop(dispatcher,reinterpret_cast<void*>(address))==nullptr&&released==1&&locked==3&&unlocked==3&&!bad);
 require(HeapFree(heap,0,current)!=0);
 // Execute the same original timeout tail with the actual installed retention hook.
 {
  rf::HookManager hooks(image,0xa0000);hooks.install("retention",rf::multiplayer_context_retention::hooks_at(base));
  auto reserved=HeapAlloc(heap,0,56);require(reserved!=nullptr);expire_context(reserved,expired_node);require(expired_frees==1&&!bad);
  auto fresh=HeapAlloc(heap,0,56);require(fresh&&fresh!=reserved);auto fresh_node=static_cast<std::uintptr_t*>(HeapAlloc(heap,0,12));require(fresh_node!=nullptr);
  head[0]=head[1]=reinterpret_cast<std::uintptr_t>(fresh_node);fresh_node[0]=fresh_node[1]=sentinel;fresh_node[2]=reinterpret_cast<std::uintptr_t>(fresh);*reinterpret_cast<unsigned*>(dispatcher+0x34)=1;
  require(pop(dispatcher,reserved)==nullptr&&released==1&&*reinterpret_cast<unsigned*>(dispatcher+0x34)==1);
  require(pop(dispatcher,fresh)==fresh&&released==2&&*reinterpret_cast<unsigned*>(dispatcher+0x34)==0&&locked==5&&unlocked==5&&!bad);
  // Test-only teardown: every injected response is finished before releasing fixtures.
  require(HeapFree(heap,0,reserved)&&HeapFree(heap,0,fresh));
 }
 require(!memcmp(image+0x39301,timeout_tail,sizeof(timeout_tail)));HeapDestroy(heap);VirtualFree(image,0,MEM_RELEASE);
 std::cout<<"PASS: actual x86 Windows heap reused a freed 56-byte context after "<<tries+1<<" allocation(s); original popCallback removed and returned the newer request for the old opaque address. Unmatched and already-consumed controls pass. Original timeout free tail executed before reuse. Installed retention hook preserves the old allocation; late lookup leaves the fresh request intact and its own lookup succeeds. Timeout visitor/destructor and SDK response delivery are outside this fixture.\n";return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
