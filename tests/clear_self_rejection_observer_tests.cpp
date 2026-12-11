#include <windows.h>
#include <cstdio>
#include <cstring>
#include <vector>
#include <stdexcept>
#include "rejoin_fixture.hpp"
#include "fixes/multiplayer_close_guard/module.hpp"
#include "fixes/multiplayer_rejoin_guard/module.hpp"
#include "fixes/multiplayer_callback_lifetime/rejected_clear_self.hpp"
#include "callback_context_fixture.hpp"
using byte=unsigned char;
byte* image;void* node;void* ctx;unsigned node_frees,context_frees;
template<class T>T& at(void* p,unsigned o){return *reinterpret_cast<T*>(static_cast<byte*>(p)+o);}
void check(bool b){if(!b){puts("FAIL");ExitProcess(2);}}
int __cdecl lock(void*){return 0;}
int __cdecl unlock(void*){return 0;}
void __cdecl release(void* p,unsigned n){if(p==node&&n==12)++node_frees;else if(p==ctx&&n==56)++context_frees;else check(false);}
void jump(unsigned r,void* t){image[r]=0xe9;at<unsigned>(image,r+1)=unsigned(reinterpret_cast<uintptr_t>(t)-reinterpret_cast<uintptr_t>(image+r+5));}
__declspec(naked)void run(void*,void*,void*,long){__asm{
 push ebp
 push ebx
 push esi
 push edi
 mov ebx,[esp+20]
 mov ebp,[esp+24]
 mov esi,[esp+28]
 mov eax,[esp+32]
 call ebx
 pop edi
 pop esi
 pop ebx
 pop ebp
 ret
}}
void load(const char* name,unsigned r,unsigned size){FILE* f=nullptr;fopen_s(&f,name,"rb");check(f);check(fread(image+r,1,size,f)==size);check(fgetc(f)==EOF);fclose(f);}
int main(int argc,char**argv){
 check(argc==4);SetErrorMode(SEM_FAILCRITICALERRORS|SEM_NOGPFAULTERRORBOX);
 image=static_cast<byte*>(VirtualAlloc(nullptr,0xc0000,MEM_COMMIT|MEM_RESERVE,PAGE_EXECUTE_READWRITE));check(image);
 load_rejoin_fixture(image);
 for(auto& s:segments)memcpy(image+s.rva,s.bytes.data(),s.bytes.size());
 for(auto r:relocs)at<unsigned>(image,r)+=unsigned(reinterpret_cast<uintptr_t>(image)-0x10000000);
 load(argv[1],0x377b0,0x1d);image[0x377cd]=0xc3;
 load(argv[2],0x38330,22);at<void*>(image,0x38338)=image+0x9c674;
 at<void*>(image,0x98058)=reinterpret_cast<void*>(lock);at<void*>(image,0x98054)=reinterpret_cast<void*>(unlock);
 jump(0x864c6,reinterpret_cast<void*>(release));
 load(argv[3],0x22ff0,24);
 at<void*>(image,0x9c684)=image+0x22ff0;
 rf::HookManager manager(image,0xc0000);
 auto hooks=rf::multiplayer_callback_lifetime::rejected_clear_self_hooks_at(reinterpret_cast<uintptr_t>(image));
 auto rejoin=rf::multiplayer_rejoin_guard::hooks_at(reinterpret_cast<uintptr_t>(image));
 auto all_shared=rf::multiplayer_close_guard::hooks_at(reinterpret_cast<uintptr_t>(image));
 std::vector<rf::HookRequest> shared;
 for(const auto& h:all_shared)if(h.name=="close_delete")shared.push_back(h);
 check(shared.size()==1);manager.install("shared",shared);
 rf::multiplayer_rejoin_guard::connect_shared_observers(true);
 unsigned cases=0;
 for(unsigned phase=0;phase<3;++phase){
 if(phase==1)manager.install("clear",hooks);
 if(phase==2)manager.remove("clear");
 for(unsigned present=0;present<2;++present)for(long hr:{long(0x8007000e),long(0x80070057),long(0x892356f3),-1L}){
 byte frame[0x300]{},proxy[0x500]{},head[12]{},entry[12]{},context[56]{},source[8]{};
 auto bp=frame+0x290;*reinterpret_cast<void**>(bp-0x270)=proxy;*reinterpret_cast<void**>(bp-0x26c)=proxy+0x30;
 at<void*>(proxy,0x60)=head;at<unsigned>(proxy,0x64)=present;
 at<void*>(head,0)=present?entry:head;at<void*>(head,4)=present?entry:head;
 at<void*>(entry,0)=head;at<void*>(entry,4)=head;at<void*>(entry,8)=context;
 at<void*>(source,0)=image+0x9c674;at<void*>(source,4)=proxy;
 auto copied=reinterpret_cast<void*(__thiscall*)(void*,void*)>(image+0x38330)(source,context);
 check(copied==context&&at<void*>(context,0)==image+0x9c674&&at<void*>(context,4)==proxy);
 at<void*>(context,0x24)=context;context[0x28]=4;proxy[0x498]=1;node=entry;ctx=context;node_frees=context_frees=0;
 run(image+0x377b0,bp,context,hr);
 const bool cleaned=phase==1&&present;
 check(proxy[0x498]==0&&node_frees==present&&context_frees==unsigned(cleaned));
 check(at<void*>(context,0x24)==(cleaned?nullptr:context)&&at<void*>(context,4)==proxy);
 check(at<unsigned>(proxy,0x64)==0&&at<void*>(head,0)==head&&at<void*>(head,4)==head);
 // A repeated rejection for the same detached key must not free it again.
 run(image+0x377b0,bp,context,hr);
 check(node_frees==present&&context_frees==unsigned(cleaned));
 printf("case=%u phase=%u present=%u status=%08lx context_frees=%u\n",cases++,phase,present,hr,context_frees);
 }
 }
 unsigned refused=0;
 for(unsigned i=0;i<12;++i){image[0x377c1+i]^=1;bool denied=false;
 try{rf::multiplayer_callback_lifetime::rejected_clear_self_hooks_at(reinterpret_cast<uintptr_t>(image));}catch(const std::runtime_error&){denied=true;}
 image[0x377c1+i]^=1;check(denied);++refused;}
 check(cases==24&&refused==12);
 check(rf::multiplayer_rejoin_guard::healthy()&&rf::multiplayer_close_guard::healthy());
 rf::multiplayer_rejoin_guard::connect_shared_observers(false);manager.remove("shared");
 VirtualFree(image,0,MEM_RELEASE);puts("PASS 24 original/installed/removed ClearSelf cases, repeated detached key, original inline copy/delete through production close/rejoin adapters and 12 guard refusals; no SDK/game/network.");
}
