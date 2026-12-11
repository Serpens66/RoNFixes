#include <windows.h>
#include <cstring>
#include <cstdlib>
#include <array>
#include <string>
#include <iostream>
#include <stdexcept>
#include "saved_transition_fixture.hpp"
#include "core/config.hpp"
#include "fixes/multiplayer_saved_transition/module.hpp"
bool before,after;unsigned updates,clears,queries;
void require(bool v){if(!v)throw std::runtime_error("saved transition branch contract");}
bool __fastcall saved(void*,void*){++queries;return updates?after:before;}
void refresh_role();
void __fastcall update(void*,void*,void*){++updates;refresh_role();}
void __fastcall clear(void*,void*){++clears;}
void jump(unsigned char* p,void* to){p[0]=0xe9;*reinterpret_cast<unsigned*>(p+1)=static_cast<unsigned>(reinterpret_cast<std::uintptr_t>(to)-reinterpret_cast<std::uintptr_t>(p+5));}
__declspec(naked) void invoke(void*,unsigned){__asm{
 push ebp
 mov ebp,esp
 sub esp,0x2e0
 mov dword ptr [ebp-0x2d0],0
 mov dword ptr [ebp-0x2d4],0
 mov dword ptr [ebp-0x2d8],0
 push edi
 push esi
 xor edi,edi
 mov eax,[ebp+12]
 call dword ptr [ebp+8]
 pop esi
 pop edi
 mov esp,ebp
 pop ebp
 ret
}}

// String helpers are ABI adapters. The event-array selection, ID scan and branch are native.
struct Text { union { char small[16]; char* ptr; }; unsigned length,capacity; };
struct Member { const char* id; unsigned rest[4]; };
struct Event { unsigned type; void* lobby; unsigned flags; unsigned properties[4]; unsigned count; Member* members; };
static_assert(sizeof(Text)==24 && sizeof(Member)==20 && offsetof(Event,count)==0x1c);
unsigned allocations;
const char* data(const Text& t){return t.capacity>15?t.ptr:t.small;}
Text* __fastcall construct(Text* t,void*,const char* bytes,unsigned length){
 t->length=length;t->capacity=length>15?length:15;
 char* out=t->small;
 if(length>15){out=static_cast<char*>(std::malloc(length+1));if(!out)std::abort();t->ptr=out;++allocations;}
 std::memcpy(out,bytes,length);out[length]=0;return t;
}
Text* __fastcall copy_text(Text* to,void*,const Text* from){return construct(to,nullptr,data(*from),from->length);}
void __cdecl release(void* p,unsigned){std::free(p);--allocations;}
bool __cdecl equal_text(const char* a,unsigned an,const char* b,unsigned bn){return an==bn&&!std::memcmp(a,b,an);}
void __cdecl cleanup(Text* t){if(t->capacity>15)release(t->ptr,t->capacity+1);}
Text* updated_host;const char* updated_name;
void refresh_role(){if(updated_host){cleanup(updated_host);construct(updated_host,nullptr,updated_name,static_cast<unsigned>(std::strlen(updated_name)));}}
__declspec(naked) void invoke_event(void*,Event*,void*,void*){__asm{
 push ebp
 mov ebp,esp
 sub esp,0x320
 push esi
 push edi
 mov esi,[ebp+16]
 mov [ebp-0x2d8],esi
 lea edi,[esi+0x88]
 mov eax,[ebp+12]
 mov [ebp-0x2d4],eax
 mov edx,[ebp+20]
 mov [ebp-0x2d0],edx
 mov dword ptr [ebp-0x2cc],0
 call dword ptr [ebp+8]
 lea eax,[ebp-0x34]
 push eax
 call cleanup
 add esp,4
 pop edi
 pop esi
 mov esp,ebp
 pop ebp
 ret
}}

int main(){try{
 require(!rf::Config{}.enabled("multiplayer_saved_transition"));
 require(rf::parse_config("[fixes]\nmultiplayer_saved_transition=true\n").enabled("multiplayer_saved_transition"));
 auto image=static_cast<unsigned char*>(VirtualAlloc(nullptr,0xa0000,MEM_COMMIT|MEM_RESERVE,PAGE_EXECUTE_READWRITE));require(image!=nullptr);
 memcpy(image+0x36e45,decision_body,sizeof(decision_body));memcpy(image+0x36fd1,self_body,sizeof(self_body));
 memcpy(image+0x36cc1,selector_body,sizeof(selector_body));
 // The only absolute operand is the original invalid-parameter import, not used by valid IDs.
 *reinterpret_cast<unsigned*>(image+0x36e0a)=static_cast<unsigned>(reinterpret_cast<std::uintptr_t>(image+0x982c8));
 jump(image+0x2aa0,reinterpret_cast<void*>(construct));jump(image+0x7330,reinterpret_cast<void*>(copy_text));
 jump(image+0x9320,reinterpret_cast<void*>(equal_text));jump(image+0x864c6,reinterpret_cast<void*>(release));
 image[0x36e90]=0xc3;image[0x36fde]=0xc3;
 jump(image+0x4d10,reinterpret_cast<void*>(saved));jump(image+0xe910,reinterpret_cast<void*>(update));jump(image+0x37390,reinterpret_cast<void*>(clear));
 FlushInstructionCache(GetCurrentProcess(),image,0xa0000);
 unsigned cases=0;
 for(bool first_self:{false,true})for(bool old:{false,true})for(bool next:{false,true}){
  before=old;after=next;updates=clears=queries=0;invoke(image+0x36e45,first_self);
  require(updates==1&&clears==(!first_self&&!old&&next?1u:0u));
  require(queries==(first_self?0u:old?1u:2u));++cases;
 }

 unsigned event_cases=0;
 rf::HookManager manager(image,0xa0000);
 auto hooks=rf::multiplayer_saved_transition::hooks_at(reinterpret_cast<std::uintptr_t>(image));
 unsigned guards=0,rollbacks=0;
 for(auto region:{std::pair<unsigned,unsigned>{0x36e45,sizeof(decision_body)}, {0x36fd1,sizeof(self_body)}})
  for(unsigned i=0;i<region.second;++i){image[region.first+i]^=1;bool refused=false;
   try{rf::multiplayer_saved_transition::hooks_at(reinterpret_cast<std::uintptr_t>(image));}catch(...){refused=true;}
   image[region.first+i]^=1;require(refused);++guards;
  }
 for(unsigned i=0;i<2;++i){bool refused=false;
  try{manager.install_test_failure("saved",hooks,i);}catch(...){refused=true;}
  require(refused&&manager.count()==0&&!memcmp(image+0x36e45,decision_body,sizeof(decision_body)));++rollbacks;
 }
 for(unsigned pass=0;pass<3;++pass){
  if(pass==1)manager.install("saved",hooks);
  if(pass==2){manager.remove("saved");require(!memcmp(image+0x36e45,decision_body,sizeof(decision_body)));}

 for(bool long_id:{false,true})for(bool cached_self:{false,true})for(unsigned shape=0;shape<6;++shape)for(unsigned role_mode=0;role_mode<3;++role_mode)for(bool is_game:{false,true}){
  std::string self=long_id?"self-id-01234567890123456789012345":"self";
  std::string other=long_id?"peer-id-01234567890123456789012345":"peer";
  // Separate storage proves content comparison, rather than pointer equality.
  std::string self_copy=self;
  std::array<unsigned char,0x480> proxy{};
  std::array<unsigned char,0x16c> lobby{};
  *reinterpret_cast<const char**>(proxy.data()+0x478)=self.c_str();
  auto host=reinterpret_cast<Text*>(lobby.data()+0x134);
  const auto& owner=cached_self?self:other;
  construct(host,nullptr,owner.c_str(),static_cast<unsigned>(owner.size()));
  Member members[2]={{self_copy.c_str(),{}},{other.c_str(),{}}};
  // 0=empty, 1=self, 2=peer, 3=self+peer, 4=peer+self, 5=peer+peer.
  Event event{};event.lobby=reinterpret_cast<void*>(0x1234);
  *reinterpret_cast<void**>(proxy.data()+0x46c)=is_game?event.lobby:reinterpret_cast<void*>(0x5678);event.count=shape==0?0:shape<3?1:2;event.members=members;
  if(shape==2||shape==4||shape==5)members[0].id=other.c_str();
  if(shape==4)members[1].id=self_copy.c_str();
  bool selected_self=shape==0?cached_self:shape==1||shape==3;
  for(bool old:{false,true})for(bool next:{false,true}){
   before=old;after=next;updates=clears=queries=0;
   cleanup(host);construct(host,nullptr,owner.c_str(),static_cast<unsigned>(owner.size()));
   const std::string role_after=role_mode==2?"":(cached_self!=(role_mode==1))?self:other;
   updated_host=host;updated_name=role_after.c_str();
   invoke_event(image+0x36cc1,&event,proxy.data(),lobby.data());
   bool fixed=pass==1&&is_game;
   bool protected_host=fixed?(role_mode==2||cached_self!=(role_mode==1)):selected_self;
   require(updates==1&&clears==(!protected_host&&!old&&next?1u:0u));
   require(queries==((fixed||!selected_self)?(old?1u:2u):0u));
   require(allocations==(long_id&&role_mode!=2?1u:0u));++event_cases;
  }
  updated_host=nullptr;cleanup(host);require(allocations==0);
 }
 }
 VirtualFree(image,0,MEM_RELEASE);
 std::cout<<"PASS "<<cases<<" native branch cases; "<<event_cases<<" original/two-hooks/restored selector cases including role changes during refresh; "<<guards<<" byte guards; "<<rollbacks<<" activation rollbacks. String and cache helpers are adapters; no game/SDK call.\n";return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
