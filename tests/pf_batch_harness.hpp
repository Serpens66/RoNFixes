#pragma once
#include "pf_batch_fixture.hpp"
namespace pf_test {
byte* image;
unsigned prepared,completed,released;
void check(bool x,int l){if(!x){std::printf("FAIL line %d\n",l);ExitProcess(2);}}
template<class T>T& at(void* p,unsigned o){return *reinterpret_cast<T*>(static_cast<byte*>(p)+o);}
void jump(unsigned r,void* t){image[r]=0xe9;at<unsigned>(image,r+1)=unsigned(reinterpret_cast<uintptr_t>(t)-reinterpret_cast<uintptr_t>(image+r+5));}
__declspec(naked) void guard(){__asm ret}
void __fastcall empty_list(void* p,void*){require(at<void*>(p,0)==p&&at<void*>(p,4)==p);}
void __fastcall empty_array(void* p,void*){require(at<unsigned>(p,0)==0&&at<unsigned>(p,4)==0);}
void __fastcall release_handles(void*,void*,void* e){require(at<unsigned>(e,0)<2);++released;}
void __fastcall before(void*,void*,void* e,unsigned callback_context){require(at<unsigned>(e,0)<2&&callback_context==0);++prepared;}
void __fastcall after(void*,void*,void* e,unsigned callback_context){require(at<unsigned>(e,0)<2&&callback_context==0);++completed;}
void __stdcall enter_lock(CRITICAL_SECTION* p){EnterCriticalSection(p);}
void __stdcall leave_lock(CRITICAL_SECTION* p){LeaveCriticalSection(p);}
void init_list(void* p){at<void*>(p,0)=at<void*>(p,4)=p;}
unsigned count(void* p){unsigned n=0;for(auto q=at<void*>(p,4);q!=p;q=at<void*>(q,4)){require(q&&++n<=16);}return n;}
void initialize(){
 image=static_cast<byte*>(VirtualAlloc(nullptr,0x340000,MEM_COMMIT|MEM_RESERVE,PAGE_EXECUTE_READWRITE));require(image);
 for(auto& s:pf_bytes::segments)std::memcpy(image+s.rva,s.bytes.data(),s.bytes.size());
 for(auto r:pf_bytes::relocs)at<unsigned>(image,r)+=unsigned(reinterpret_cast<uintptr_t>(image)-0x10000000);
 // Disable tracing and adapt only dependencies outside the list lifecycle under test.
 at<void*>(image,0x324000)=image+0x324000;
 at<void*>(image,0x278228)=reinterpret_cast<void*>(enter_lock);
 at<void*>(image,0x278220)=reinterpret_cast<void*>(leave_lock);
 at<void*>(image,0x278718)=reinterpret_cast<void*>(guard);
 jump(0x157bb0,reinterpret_cast<void*>(guard));jump(0x1aad0,reinterpret_cast<void*>(empty_list));
 jump(0x41f10,reinterpret_cast<void*>(empty_array));jump(0x4c9c0,reinterpret_cast<void*>(release_handles));
}
using Start=long(__thiscall*)(void*,unsigned*,void***);
using Finish=long(__thiscall*)(void*,unsigned,void**);
using Insert=void(__thiscall*)(void*,void*);
long start(void* m,unsigned* n,void*** e){return reinterpret_cast<Start>(image+0x4ce80)(m,n,e);}
long finish(void* m,unsigned n,void** e){return reinterpret_cast<Finish>(image+0x4bef0)(m,n,e);}
struct Manager {
 byte data[0x80]{},node[0x40]{};void* storage[16]{};
 void* table[2]{reinterpret_cast<void*>(before),reinterpret_cast<void*>(after)};
 void* cb[1]{table};void* callbacks[2]{cb,cb};
 Manager(){
  at<void*>(data,0)=callbacks;
  InitializeCriticalSection(reinterpret_cast<CRITICAL_SECTION*>(data+0x14));
  for(unsigned o:{0x30u,0x38u,0x40u,0x48u})init_list(data+o);
  at<void*>(data,0x54)=storage;at<unsigned>(data,0x58)=16;
  prepared=completed=released=0;
  reinterpret_cast<Insert>(image+0x39210)(data+0x38,node);
 }
 ~Manager(){DeleteCriticalSection(reinterpret_cast<CRITICAL_SECTION*>(data+0x14));}
};
}
