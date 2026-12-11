#include <windows.h>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <vector>
#include <stdexcept>
#include "departure_fixture.hpp"
#include "fixes/multiplayer_departure_identity/module.hpp"
#include <string>
#include "core/config.hpp"
#include <algorithm>
using byte=unsigned char;
byte* image; unsigned allocations=0, destructors=0;
template<class T>T& at(void* p,unsigned off){return *reinterpret_cast<T*>(static_cast<byte*>(p)+off);}
unsigned active_case;
void check(bool ok,unsigned line){if(!ok){std::cerr<<"assertion line="<<line<<" case="<<active_case<<"\n";ExitProcess(91);}}
#define require(x) check((x),__LINE__)
void jump(unsigned rva,void* target){image[rva]=0xe9;at<unsigned>(image,rva+1)=static_cast<unsigned>(reinterpret_cast<uintptr_t>(target)-reinterpret_cast<uintptr_t>(image+rva+5));}
void* __fastcall copy_members(void* out,void*,void* in){
 const auto size=at<byte*>(in,4)-at<byte*>(in,0);require(size>=0&&size<=8*0x60);
 auto ptr=size?static_cast<byte*>(std::malloc(size)):nullptr;if(size){require(ptr);std::memcpy(ptr,at<void*>(in,0),size);++allocations;}
 at<void*>(out,0)=ptr;at<void*>(out,4)=ptr?ptr+size:nullptr;at<void*>(out,8)=ptr?ptr+size:nullptr;return out;
}
void __fastcall destroy_member(void*,void*){++destructors;}
void __cdecl release(void* p){require(p&&allocations);--allocations;std::free(p);}
void borrowed_string(void* out,const wchar_t* text){const size_t n=wcslen(text);std::memset(out,0,24);at<unsigned>(out,16)=static_cast<unsigned>(n);at<unsigned>(out,20)=n<8?7:static_cast<unsigned>(n);if(n<8)std::memcpy(out,text,(n+1)*2);else at<const wchar_t*>(out,0)=text;}
struct HeapString {void* raw;void* data;unsigned bytes;};
std::vector<HeapString> heap_strings;
void set_string(void* out,const wchar_t* value){
 borrowed_string(out,value);const unsigned bytes=static_cast<unsigned>((wcslen(value)+1)*2);
 if(wcslen(value)<8)return;
 void* raw=std::malloc(bytes+(bytes>=4096?35:0));require(raw);
 void* data=bytes>=4096?reinterpret_cast<void*>((reinterpret_cast<uintptr_t>(raw)+35)&~uintptr_t(31)):raw;
 if(bytes>=4096)*reinterpret_cast<void**>(static_cast<byte*>(data)-4)=raw;
 std::memcpy(data,value,bytes);at<void*>(out,0)=data;heap_strings.push_back({raw,data,bytes});
}
void __cdecl free_string(void* raw){
 auto it=std::find_if(heap_strings.begin(),heap_strings.end(),[&](const auto& s){return s.raw==raw;});
 require(it!=heap_strings.end());std::free(raw);heap_strings.erase(it);
}
void __cdecl deallocate_string_impl(void* data,unsigned count,unsigned width){
 auto it=std::find_if(heap_strings.begin(),heap_strings.end(),[&](const auto& s){return s.data==data;});
 require(it!=heap_strings.end()&&width==2&&count*width==it->bytes);free_string(it->raw);
}
// Native _Deallocate uses ECX/EDX plus a caller-cleaned width argument.
__declspec(naked) void deallocate_string(){
 __asm {
  push dword ptr [esp+4]
  push edx
  push ecx
  call deallocate_string_impl
  add esp,12
  ret
 }
}
void* active_sys;bool remove_during_log;
void __fastcall tidy_members(void* vector,void*){
 auto begin=at<byte*>(vector,0);auto end=at<byte*>(vector,4);
 for(auto p=begin;p!=end;p+=0x60)destroy_member(p,nullptr);
 if(begin)release(begin);std::memset(vector,0,12);
}
void* __fastcall assign_id(void* out,void*,void* in,unsigned offset,unsigned count){
 require(offset==0&&count==0xffffffffu);
 const auto text=at<unsigned>(in,20)<8?static_cast<wchar_t*>(in):at<wchar_t*>(in,0);
 set_string(out,text);return out;
}
void snapshot(void* sys,byte members[8][0x60],const std::vector<const wchar_t*>& ids){
 require(ids.size()<=8);
 for(unsigned i=0;i<ids.size();++i)borrowed_string(members[i],ids[i]);
 at<void*>(sys,0x12c)=members;
 at<void*>(sys,0x130)=reinterpret_cast<byte*>(members)+ids.size()*0x60;
 at<void*>(sys,0x134)=at<void*>(sys,0x130);
}
struct NativeId {byte data[24];};
void* observed; unsigned destroy_calls;
void* __fastcall string_ctor(void* self,void*,const char*){std::memset(self,0,20);return self;}
void* __fastcall string_append(void* self,void*,void*){return self;}
void __fastcall string_close(void*,void*){}
const char* __fastcall string_chars(void*,void*){return "probe";}
void* __fastcall player_name(void*,void*,void* out){std::memset(out,0,20);return out;}
void __fastcall log_string(void*,void*,void*){if(remove_during_log)at<void*>(active_sys,12)=nullptr;}
void __cdecl log_format(void*,const wchar_t*,...){}
void* __cdecl cast_player(void* player,unsigned,void*,void*,unsigned){return player;}
void __fastcall record_destroy(void*,void*,void* player,int release_player){
 require(release_player==1);observed=player;++destroy_calls;
}
LONG WINAPI report_exception(EXCEPTION_POINTERS* info){
 std::cerr<<"native exception code="<<std::hex<<info->ExceptionRecord->ExceptionCode
          <<" address="<<info->ExceptionRecord->ExceptionAddress
          <<" exe="<<GetModuleHandleW(nullptr)<<" access="<<info->ExceptionRecord->ExceptionInformation[1]<<" eax="<<info->ContextRecord->Eax<<" ecx="<<info->ContextRecord->Ecx<<" edx="<<info->ContextRecord->Edx<<" image="<<static_cast<void*>(image)<<" case="<<std::dec<<active_case<<"\n";
 return EXCEPTION_EXECUTE_HANDLER;
}
int main(){try{
    require(!rf::Config{}.enabled("multiplayer_departure_identity"));
    require(rf::parse_config("[fixes]\nmultiplayer_departure_identity=true\n").enabled("multiplayer_departure_identity"));
    rf::BuildIdentity identity;
    identity.machine=IMAGE_FILE_MACHINE_I386;
    identity.sha256="d716caafa565fbe9a914ae912b981573d14e7fa19efb73d500bbd5016de6ab60";
    identity.guid="51c234a4-72ac-40a1-9c6e-752f236961d7";
    identity.age=1;
    require(rf::multiplayer_departure_identity::supported(identity));
    auto wrong=identity; wrong.age=2; require(!rf::multiplayer_departure_identity::supported(wrong));
    wrong=identity; wrong.guid[0]='0'; require(!rf::multiplayer_departure_identity::supported(wrong));
    wrong=identity; wrong.sha256[0]='0'; require(!rf::multiplayer_departure_identity::supported(wrong));
    wrong=identity; wrong.machine=IMAGE_FILE_MACHINE_AMD64; require(!rf::multiplayer_departure_identity::supported(wrong));

 SetErrorMode(SEM_FAILCRITICALERRORS|SEM_NOGPFAULTERRORBOX);
 SetUnhandledExceptionFilter(report_exception);
 image=static_cast<byte*>(VirtualAlloc(nullptr,0x120000,MEM_RESERVE|MEM_COMMIT,PAGE_EXECUTE_READWRITE));require(image);
 for(auto& s:segments)std::memcpy(image+s.rva,s.bytes.data(),s.bytes.size());
 for(auto r:relocs)at<unsigned>(image,r)+=static_cast<unsigned>(reinterpret_cast<uintptr_t>(image)-0x10000000);
 jump(0x1c770,reinterpret_cast<void*>(copy_members));jump(0x1d230,reinterpret_cast<void*>(tidy_members));
 jump(0x1d610,reinterpret_cast<void*>(assign_id));jump(0x18a90,reinterpret_cast<void*>(record_destroy));
 jump(0x33a0,reinterpret_cast<void*>(string_ctor));jump(0x9700,reinterpret_cast<void*>(string_append));
 jump(0x9480,reinterpret_cast<void*>(string_append));jump(0x35a0,reinterpret_cast<void*>(string_close));
 jump(0x13ad0,reinterpret_cast<void*>(string_chars));jump(0x13d80,reinterpret_cast<void*>(player_name));
 jump(0x64086,reinterpret_cast<void*>(cast_player));
 jump(0x139c0,reinterpret_cast<void*>(deallocate_string));
 at<void*>(image,0x6f210)=reinterpret_cast<void*>(free_string);
 rf::HookManager manager(image,0x120000);
 auto requests=rf::multiplayer_departure_identity::hooks_at(reinterpret_cast<uintptr_t>(image));
 const std::vector<byte> local1(image+0x1a7f5,image+0x1a802),local2(image+0x1af8b,image+0x1af98);
 unsigned cases=0,fixed_wrong=0,original_wrong=0;
 for(unsigned patched=0;patched<2;++patched){
  if(patched)manager.install("departure_identity",requests);
  for(unsigned length:{1u,7u,8u,16u,2047u,2048u}){
   std::wstring a(length,L'a'),b(length,L'b'),c(length,L'c'),unknown(length,L'u');
   const wchar_t* ids[]={a.c_str(),b.c_str(),c.c_str()};
   const std::vector<std::vector<const wchar_t*>> lists={{ids[0],ids[1],ids[2]},{ids[1],ids[2]}, {}};
   for(const auto& list:lists)for(const auto sender:{b.c_str(),unknown.c_str(),L""})
   for(unsigned index:{0u,1u,2u,0xffffffffu})for(unsigned mutation=0;mutation<3;++mutation){
    byte sys[0x140]{},members[8][0x60]{},players[3][0xb0]{};void* table[48]{};
    table[0x90/4]=image+0x1b000;table[0xb4/4]=reinterpret_cast<void*>(log_string);table[0xbc/4]=reinterpret_cast<void*>(log_format);
    at<void*>(sys,0)=table;at<unsigned>(sys,4)=3;at<void*>(image,0x11e5f4)=sys;
    for(unsigned i=0;i<3;++i){borrowed_string(players[i]+0x2c,ids[i]);at<void*>(sys,8+i*4)=players[i];}
    if(mutation==1)at<void*>(sys,12)=nullptr;
    active_sys=sys;remove_during_log=mutation==2;
    snapshot(sys,members,list);
    for(unsigned repeat=0;repeat<2;++repeat){
     active_case=cases;NativeId from{};set_string(from.data,sender);
     byte packet[5]={0x85};at<unsigned>(packet,1)=index;
     observed=reinterpret_cast<void*>(1);destroy_calls=0;destructors=0;
     reinterpret_cast<void(__thiscall*)(void*,NativeId,void*,unsigned)>(image+0x19ae0)(sys,from,packet,5);
     void* sender_target=wcscmp(sender,b.c_str())==0?at<void*>(sys,12):nullptr;
     void* expected=sender_target;
     if(!patched){expected=nullptr;if(index<list.size())for(unsigned i=0;i<3;++i)
       if(wcscmp(ids[i],list[index])==0)expected=at<void*>(sys,8+i*4);}
     require(destroy_calls==1&&observed==expected&&allocations==0&&heap_strings.empty());
     require(destructors==(patched?0:list.size()));
     if(observed!=sender_target){if(patched)++fixed_wrong;else ++original_wrong;}
     // Simulate roster removal between repeated messages; actual destruction stays observational.
     for(unsigned i=0;i<3;++i)if(at<void*>(sys,8+i*4)==observed)at<void*>(sys,8+i*4)=nullptr;
     ++cases;
    }
   }
  }
 }
 require(cases==2592&&fixed_wrong==0&&original_wrong>0);
 require(std::memcmp(image+0x1a7f5,local1.data(),local1.size())==0&&std::memcmp(image+0x1af8b,local2.data(),local2.size())==0);
 manager.remove("departure_identity");
 require(std::memcmp(image+requests[0].rva,requests[0].expected.data(),requests[0].expected.size())==0);
 image[requests[0].rva]=0x90;bool refused=false;
 try{manager.validate(requests);}catch(const std::exception&){refused=true;}require(refused);
 std::cout<<"PASS departure hook: cases="<<cases<<" original_wrong="<<original_wrong<<" fixed_wrong="<<fixed_wrong
          <<"; inline/heap cleanup, repeated departure, logging mutation, unchanged local calls, rollback, signature refusal\n";
 VirtualFree(image,0,MEM_RELEASE);return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<"\n";return 1;}}
