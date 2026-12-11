#include <windows.h>
#include <vector>
#include <cstdio>
#include <cstring>
#include <cstdint>
#include "endpoint_fixture.hpp"
#include "fixes/multiplayer_endpoint_identity/module.hpp"
#include <string>
#include <cstdlib>
#include <algorithm>
using byte=unsigned char;
static byte* image;
static unsigned shared[32],callbacks[24],state[3],node[9],head[9],buckets[2];
static unsigned joins,leaves,frees,last_reason;
static unsigned join_vtable[3],leave_vtable[3],join_holder,leave_holder;
static bool null_id;
static std::string user_id;
struct Allocation {void* raw; unsigned bytes;};
static std::vector<Allocation> allocations;
static void check(bool ok,unsigned line) {if(!ok){std::fprintf(stderr,"check failed at %u\n",line);ExitProcess(91);}}
#define require(x) check((x),__LINE__)
static unsigned ptr(const void* p){return reinterpret_cast<unsigned>(p);}
static unsigned& at(void* p,unsigned off){return *reinterpret_cast<unsigned*>(static_cast<byte*>(p)+off);}
static void jump(unsigned rva,void* target){image[rva]=0xe9;at(image,rva+1)=ptr(target)-ptr(image+rva+5);}
static long __stdcall entity(void* endpoint,const char** out){require(endpoint==reinterpret_cast<void*>(1)||endpoint==reinterpret_cast<void*>(2));*out=null_id?nullptr:user_id.c_str();return 0;}
static void* __fastcall string_construct(void* self,void*,const char* s,unsigned n){
 require(n==user_id.size());std::memset(self,0,24);
 void* data=self;
 if(n>=16){
  const bool large=n+1>=0x1000;
  const unsigned bytes=n+1+(large?35:0);
  void* raw=std::malloc(bytes);require(raw!=nullptr);
  data=large?reinterpret_cast<void*>((ptr(raw)+35)&~31u):raw;
  if(large)*reinterpret_cast<unsigned*>(static_cast<byte*>(data)-4)=ptr(raw);
  allocations.push_back({raw,bytes});at(self,0)=ptr(data);
 }
 std::memcpy(data,s,n);static_cast<char*>(data)[n]=0;
 at(self,16)=n;at(self,20)=n>=16?n:15;return self;
}
static void key(void* s){
 void* data=at(s,20)>=16?reinterpret_cast<void*>(at(s,0)):s;
 require(at(s,16)==user_id.size() && std::memcmp(data,user_id.data(),user_id.size())==0);
}
static void* __fastcall index_adapter(void* self,void*,void* s){
 require(self==reinterpret_cast<byte*>(shared)+0x44);key(s);
 if(at(self,8)==0){
  node[0]=node[1]=ptr(head);head[0]=head[1]=ptr(node);
  string_construct(node+2,nullptr,user_id.c_str(),static_cast<unsigned>(user_id.size()));
  buckets[0]=buckets[1]=ptr(node);at(self,8)=1;
 }
 return node+8;
}
static void* __fastcall find_adapter(void* self,void*,void* result,void* s,unsigned hash){
 require(self==reinterpret_cast<byte*>(shared)+0x44);key(s);
 unsigned h=0x811c9dc5;for(unsigned char c:user_id)h=(h^c)*0x1000193;
 require(hash==h);at(result,0)=ptr(head);at(result,4)=at(self,8)?ptr(node):0;return result;
}
static void __cdecl free_adapter(void* p,unsigned size){
 if(p==node){require(size==36);++frees;return;}
 auto found=std::find_if(allocations.begin(),allocations.end(),[&](auto a){return a.raw==p;});
 require(found!=allocations.end() && found->bytes==size);
 std::free(p);allocations.erase(found);
}
static void __fastcall joined(void*,void*,void* network,void* s){require(network==shared);key(s);++joins;}
static void __fastcall left(void*,void*,void* network,void* s,unsigned* reason){require(network==shared);key(s);last_reason=*reason;++leaves;}
static void reset(){
 require(allocations.empty());
 std::memset(shared,0,sizeof shared);std::memset(callbacks,0,sizeof callbacks);
 std::memset(node,0,sizeof node);std::memset(head,0,sizeof head);
 joins=leaves=frees=0;last_reason=99;null_id=false;
 state[1]=ptr(shared);state[2]=ptr(callbacks);shared[0x3c/4]=0x1234;
 auto map=reinterpret_cast<byte*>(shared)+0x44;
 at(map,4)=ptr(head);at(map,8)=0;at(map,12)=ptr(buckets);at(map,16)=ptr(buckets+2);at(map,24)=0;
 head[0]=head[1]=ptr(head);buckets[0]=buckets[1]=ptr(head);
 join_vtable[2]=ptr(reinterpret_cast<void*>(&joined));leave_vtable[2]=ptr(reinterpret_cast<void*>(&left));
 join_holder=ptr(join_vtable);leave_holder=ptr(leave_vtable);
 callbacks[0x24/4]=ptr(&join_holder);callbacks[0x4c/4]=ptr(&leave_holder);
}
int main(){
 static_assert(sizeof(void*)==4);
 image=static_cast<byte*>(VirtualAlloc(nullptr,0xc0000,MEM_RESERVE|MEM_COMMIT,PAGE_EXECUTE_READWRITE));require(image);
 for(const auto& s:segments)std::memcpy(image+s.rva,s.bytes.data(),s.bytes.size());
 for(auto r:relocs)at(image,r)+=ptr(image)-0x10000000;
 at(image,0x981a0)=ptr(reinterpret_cast<void*>(&entity));
 jump(0x2aa0,reinterpret_cast<void*>(&string_construct));jump(0x286d0,reinterpret_cast<void*>(&index_adapter));
 jump(0x84a0,reinterpret_cast<void*>(&find_adapter));jump(0x864c6,reinterpret_cast<void*>(&free_adapter));
 image[0x86488]=0xc3; // Cookie validation is outside the private-image fixture contract.
 require(FlushInstructionCache(GetCurrentProcess(),image,0xc0000)!=FALSE);
 using Handler=void(__thiscall*)(void*,void*);
 auto create=reinterpret_cast<Handler>(image+0x27b00),destroy=reinterpret_cast<Handler>(image+0x27dd0);
 rf::HookManager manager(image,0xc0000);
 auto requests=rf::multiplayer_endpoint_identity::hooks_at(ptr(image));
 unsigned cases=0;
 for(unsigned patched=0;patched<2;++patched){
 if(patched)manager.install("endpoint_identity",requests);
 for(unsigned length:{4u,16u,4095u,4096u})for(unsigned reason=0;reason<5;++reason)for(unsigned kind=0;kind<5;++kind){
  user_id.assign(length,'p');
  reset();unsigned event[4]={12,0x1234,1,reason};
  if(kind!=2 && kind!=4){create(state,event);require(joins==1 && node[8]==1);}
  if(kind==1){event[2]=2;create(state,event);require(joins==2 && node[8]==2);event[2]=1;}
  if(kind==3)event[1]=0x9999;
  if(kind==4)null_id=true;
  event[0]=13;destroy(state,event);
  if(patched && kind==1){require(leaves==0 && frees==0 && shared[(0x44+8)/4]==1 && node[8]==2);}
  else if(kind<=2){require(leaves==1 && last_reason==reason && shared[(0x44+8)/4]==0);require(frees==(kind==2?0u:1u));}
  else {require(leaves==0 && frees==0);require(shared[(0x44+8)/4]==(kind==3?1u:0u));}
  // Release retained fixture keys only after checking the observed native/fixed result.
  if(shared[(0x44+8)/4])reinterpret_cast<void(__thiscall*)(void*)>(image+0x23c0)(node+2);
  require(allocations.empty());++cases;
 }
 }
 require(cases==200);
 manager.remove("endpoint_identity");
 require(std::memcmp(image+requests[0].rva,requests[0].expected.data(),requests[0].expected.size())==0);
 image[requests[0].rva]=0x90;bool refused=false;
 try{manager.validate(requests);}catch(const std::exception&){refused=true;}require(refused);
 VirtualFree(image,0,MEM_RELEASE);
 std::puts("PASS 200 original/fixed endpoint cases; replacement protection, native string cleanup, rollback and signature refusal");
}
