#include "fixes/multiplayer_join_failure/module.hpp"
#include "join-failure-original.hpp"
#include <windows.h>
#include <cstring>
#include <iostream>
#include <stdexcept>
void require(bool b){if(!b)throw std::runtime_error("join failure contract");}
void put(unsigned char* p,unsigned o,unsigned v){memcpy(p+o,&v,4);}
unsigned get(unsigned char* p,unsigned o){unsigned v;memcpy(&v,p+o,4);return v;}
void jump(unsigned char* p,void* fn){p[0]=0xe9;put(p,1,static_cast<unsigned>(reinterpret_cast<unsigned char*>(fn)-(p+5)));}
unsigned errors,successes,opens,dtos,players,inserts,frees;bool heap_text,countdown,mutate;int lock_mode;unsigned char* service;
unsigned char dto[0x100]{},player[8]{},control[16]{};
void* __fastcall converter(void* p,void*){return p;}
void __fastcall no_destroy(void*,void*){}
void* __fastcall convert(void*,void*,unsigned char* out,void*,void*){
 memset(out,0,24);put(out,16,heap_text?29u:2u);put(out,20,heap_text?31u:7u);
 if(heap_text){auto s=HeapAlloc(GetProcessHeap(),HEAP_ZERO_MEMORY,64);require(s!=nullptr);put(out,0,reinterpret_cast<unsigned>(s));}return out;
}
void* __fastcall insert(void* p,void*,unsigned,void*,unsigned){return p;}
void __cdecl destroy(void* p,unsigned){require(HeapFree(GetProcessHeap(),0,p)!=0);++frees;}
void __fastcall error(void*,void*,unsigned* result,void*){require(*result==0x8000ffff);++errors;if(mutate)put(service,0x734,0);}
void* __fastcall get_dto(void* p,void*){require(p==service+0x368);++dtos;return dto;}
void* __fastcall make_player(unsigned char* out,void*){++players;put(out,0,reinterpret_cast<unsigned>(player));put(out,4,reinterpret_cast<unsigned>(control));return out;}
void* __fastcall emplace(void* p,void*,void* out,void*){require(p==service+0x1e8);++inserts;return out;}
void __fastcall success(void*,void*,void* value){require(value==dto);++successes;}
void __fastcall opened(void*,void*,void** value){require(*value==player);++opens;}
int __stdcall lock_state(void*,unsigned* out){*out=lock_mode==1?1u:0u;return lock_mode==2?-1:0;}
bool __fastcall is_countdown(void*,void*){return countdown;}
int main(){try{
 using namespace rf::multiplayer_join_failure;
 constexpr unsigned size=0xc0000;auto image=(unsigned char*)VirtualAlloc(nullptr,size,MEM_COMMIT|MEM_RESERVE,PAGE_EXECUTE_READWRITE);require(image!=nullptr);
 auto base=reinterpret_cast<std::uintptr_t>(image);memcpy(image+0x17d30,body,sizeof(body));for(auto r:relocations)put(image,0x17d30+r,get(image,0x17d30+r)+static_cast<unsigned>(base-0x10000000));
 jump(image+0x878d5,reinterpret_cast<void*>(memset));jump(image+0x3c1b0,reinterpret_cast<void*>(converter));jump(image+0x3c730,reinterpret_cast<void*>(convert));jump(image+0x3c0f0,reinterpret_cast<void*>(no_destroy));
 jump(image+0x227b0,reinterpret_cast<void*>(insert));jump(image+0x864c6,reinterpret_cast<void*>(destroy));jump(image+0x4050,reinterpret_cast<void*>(get_dto));jump(image+0x217b0,reinterpret_cast<void*>(make_player));jump(image+0x21a20,reinterpret_cast<void*>(emplace));jump(image+0x4f10,reinterpret_cast<void*>(is_countdown));image[0x86488]=0xc3;put(image,0x981fc,reinterpret_cast<unsigned>(lock_state));
 rf::HookManager manager(image,size);auto hooks=hooks_at(base);unsigned guards=0;
 for(unsigned i=0;i<sizeof(body);++i){image[0x17d30+i]^=1;bool refused=false;try{hooks_at(base);}catch(const std::exception&){refused=true;}image[0x17d30+i]^=1;require(refused);++guards;}
 bool refused=false;try{manager.install_test_failure("join",hooks,0);}catch(const std::exception&){refused=true;}require(refused&&manager.count()==0);
 auto call=reinterpret_cast<void(__thiscall*)(void*,bool,void*,void*,void*)>(image+0x17d30);unsigned cases=0;
 for(unsigned pass=0;pass<3;++pass){if(pass==1)manager.install("join",hooks);if(pass==2)manager.remove("join");
 for(bool ok:{false,true})for(bool heap:{false,true})for(bool network:{false,true})for(int mode:{0,1,2})for(bool cd:{false,true})for(bool change:{false,true}){
  unsigned char object[0x940]{},message[24]{},good[40]{},bad[40]{};service=object;heap_text=heap;lock_mode=mode;countdown=cd;mutate=change;
  unsigned goodvt[3]{0,0,reinterpret_cast<unsigned>(success)},badvt[3]{0,0,reinterpret_cast<unsigned>(error)},openvt[3]{0,0,reinterpret_cast<unsigned>(opened)};
  unsigned goodobj=reinterpret_cast<unsigned>(goodvt),badobj=reinterpret_cast<unsigned>(badvt),openobj=reinterpret_cast<unsigned>(openvt);
  put(good,36,reinterpret_cast<unsigned>(&goodobj));put(bad,36,reinterpret_cast<unsigned>(&badobj));put(object,0x2c,reinterpret_cast<unsigned>(&openobj));put(object,0x734,network?17u:0u);put(message,20,15);
  put(control,4,2);put(control,8,1);errors=successes=opens=dtos=players=inserts=frees=0;
  call(object,ok,message,good,bad);
  bool successful_path=ok||pass!=1;bool final_network=network&&(ok||!change);bool emit=successful_path&&(!final_network||mode!=1||cd);
  require(errors==(!ok?1u:0u));require(successes==(successful_path?1u:0u)&&dtos==successes&&players==successes&&inserts==successes);require(opens==(emit?1u:0u));require(frees==(!ok&&heap?1u:0u));require(get(control,4)==(successful_path?1u:2u));++cases;
 }}
 require(manager.count()==0);VirtualFree(image,0,MEM_RELEASE);std::cout<<"PASS "<<cases<<" original/installed/restored complete handler cases; "<<guards<<" guard mutations; 1 activation rollback. Native branching and cleanup; string conversion/container/SDK helpers adapted; no live game.\n";return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
