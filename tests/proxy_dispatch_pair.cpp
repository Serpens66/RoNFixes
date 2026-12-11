#include <windows.h>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <stdexcept>
#include "proxy_dispatch_fixture.hpp"
namespace {
void check(bool b){if(!b)throw std::runtime_error("native proxy dispatch pair");}
void* events[2];void(*left)();void(*started)();unsigned delivered,ended,popped;
long __stdcall begin(void*,unsigned* n,void*** out){*n=2;*out=events;return 0;}
long __stdcall end(void*,unsigned n,void** out){check(n==2&&out==events&&delivered==2);++ended;return 0;}
unsigned __cdecl hash(const void*){return 0;}
void* __fastcall find(void* self,void*,void** out,const void*,unsigned){out[0]=nullptr;out[1]=*reinterpret_cast<void**>(static_cast<unsigned char*>(self)+4);return out;}
void* __fastcall pop(void*,void*,void* context){check(context!=nullptr);++popped;return context;}
void* __cdecl allocate(unsigned n){auto p=calloc(1,n);check(p!=nullptr);return p;}
void __cdecl deallocate(void* p,unsigned){free(p);}
void __cdecl tidy(void*){}
struct Deque {void* proxy;void*** map;unsigned size,off,count;};
void __fastcall grow(Deque* d,void*,unsigned){check(!d->size&&!d->map);d->map=static_cast<void***>(allocate(8*sizeof(void*)));d->size=8;}
void __fastcall destroy(Deque* d,void*){for(unsigned i=0;i<d->size;++i)free(d->map[i]);free(d->map);free(d->proxy);}
struct Receiver {void** table;bool is_leave;};
void __fastcall deliver(Receiver* self,void*,unsigned** event,long* status){check(*status==0x40200);check((**event==6)==self->is_leave);if(self->is_leave){check(delivered==0);left();}else{check(delivered==1);started();}++delivered;}
void jump(unsigned char* p,void* to){p[0]=0xe9;*reinterpret_cast<unsigned*>(p+1)=static_cast<unsigned>(reinterpret_cast<std::uintptr_t>(to)-reinterpret_cast<std::uintptr_t>(p+5));}
}
void dispatch_pair(void(*on_leave)(),void(*on_start)(),bool reverse){
 constexpr unsigned size=0xc0000;
 auto image=static_cast<unsigned char*>(VirtualAlloc(nullptr,size,MEM_COMMIT|MEM_RESERVE,PAGE_EXECUTE_READWRITE));check(image!=nullptr);
 memcpy(image+0x31500,dispatch_body,sizeof(dispatch_body));
 for(auto r:dispatch_relocations)*reinterpret_cast<unsigned*>(image+r)+=static_cast<unsigned>(reinterpret_cast<std::uintptr_t>(image)-0x10000000);
 *reinterpret_cast<void**>(image+0x981b8)=reinterpret_cast<void*>(begin);*reinterpret_cast<void**>(image+0x981b0)=reinterpret_cast<void*>(end);*reinterpret_cast<void**>(image+0x98234)=reinterpret_cast<void*>(hash);
 jump(image+0x38b00,reinterpret_cast<void*>(find));jump(image+0x39360,reinterpret_cast<void*>(pop));jump(image+0x86496,reinterpret_cast<void*>(allocate));jump(image+0x864c6,reinterpret_cast<void*>(deallocate));jump(image+0x26510,reinterpret_cast<void*>(tidy));jump(image+0x37df0,reinterpret_cast<void*>(grow));jump(image+0x37b20,reinterpret_cast<void*>(destroy));
 for(auto r:{0x39170,0x37880,0x35f90,0x86488})image[r]=0xc3;
 alignas(4) unsigned char qloc[0x49c]{};*reinterpret_cast<void**>(qloc+0x6c)=qloc;
 void* table[3]={nullptr,nullptr,reinterpret_cast<void*>(deliver)};Receiver lr{table,true},sr{table,false};
 auto lc=static_cast<unsigned char*>(allocate(0x38));auto sc=static_cast<unsigned char*>(allocate(0x38));
 *reinterpret_cast<void**>(lc+0x24)=&lr;lc[0x28]=1;*reinterpret_cast<void**>(sc+0x24)=&sr;sc[0x28]=4;
 unsigned le[4]={6,0x1234,0,static_cast<unsigned>(reinterpret_cast<std::uintptr_t>(lc))};unsigned se[6]={8,0,0x1234,0,0,static_cast<unsigned>(reinterpret_cast<std::uintptr_t>(sc))};
 events[reverse?1:0]=se;events[reverse?0:1]=le;left=on_leave;started=on_start;delivered=ended=popped=0;
 FlushInstructionCache(GetCurrentProcess(),image,size);
 reinterpret_cast<void(__thiscall*)(void*)>(image+0x31500)(qloc);
 check(delivered==2&&ended==1&&popped==2);VirtualFree(image,0,MEM_RELEASE);
}
