#include "dto_unicode_hooks.hpp"
#include "cache_protocol_hooks.hpp"
#include "unicode_result.hpp"
#include <cstring>
namespace rf::multiplayer_text_codec {
namespace {
std::uintptr_t nativeBase,returns[5];
void assign(void* p,const wchar_t* s,unsigned n){reinterpret_cast<void*(__thiscall*)(void*,const wchar_t*,unsigned)>(nativeBase+0x7b70)(p,s,n);}
void destroy(void* p){reinterpret_cast<void(__thiscall*)(void*)>(nativeBase+0x2d10)(p);}
void* __cdecl convert(void* lobby,unsigned offset,void* converter,void* output,const char* begin,const char* end){
 if(!native_cache_protocol_marked(static_cast<unsigned char*>(lobby)+offset))
  return reinterpret_cast<void*(__thiscall*)(void*,void*,const char*,const char*)>(nativeBase+0x3c730)(converter,output,begin,end);
 const auto first=reinterpret_cast<std::uintptr_t>(begin),last=reinterpret_cast<std::uintptr_t>(end);
 if(last<first||(!first&&last!=first))throw std::range_error("Invalid native UTF8 range");
 return decode_unicode_result(output,std::string_view(begin?begin:"",last-first),{assign,destroy});
}
// GetLobbyDTO saved this at EBP-d8 before any of these five calls. Preserve the
// original output/begin/end ABI and EH frame; converter destruction stays native.
__declspec(naked)void common(){__asm {
 push dword ptr[esp+12]
 push dword ptr[esp+12]
 push dword ptr[esp+12]
 push ecx
 push edx
 push dword ptr[ebp-0d8h]
 call convert
 add esp,24
 ret 12
}}
__declspec(naked)void entry0(){__asm {
 mov edx,0f4h
 push dword ptr[returns+0]
 jmp common
}}
__declspec(naked)void entry1(){__asm {
 mov edx,0d4h
 push dword ptr[returns+4]
 jmp common
}}
__declspec(naked)void entry2(){__asm {
 mov edx,0d4h
 push dword ptr[returns+8]
 jmp common
}}
__declspec(naked)void entry3(){__asm {
 mov edx,0f4h
 push dword ptr[returns+12]
 jmp common
}}
__declspec(naked)void entry4(){__asm {
 mov edx,0f4h
 push dword ptr[returns+16]
 jmp common
}}
}
std::vector<HookRequest> dto_unicode_hooks_at(std::uintptr_t base){
 if(!base||(nativeBase&&nativeBase!=base))throw std::logic_error("Invalid DTO hook base");
 const unsigned char saveThis[]={0x8b,0xf9,0x89,0xbd,0x28,0xff,0xff,0xff};
 if(std::memcmp(reinterpret_cast<const void*>(base+0x4091),saveThis,sizeof saveThis))throw std::runtime_error("DTO this-frame contract differs");
 const unsigned sites[]={0x43da,0x44c5,0x4512,0x4682,0x46cf};
 void* entries[]={reinterpret_cast<void*>(entry0),reinterpret_cast<void*>(entry1),reinterpret_cast<void*>(entry2),reinterpret_cast<void*>(entry3),reinterpret_cast<void*>(entry4)};
 std::vector<HookRequest> hooks;
 for(unsigned i=0;i<5;++i){
  std::vector<std::uint8_t> expected{0xe8,0,0,0,0};const auto delta=static_cast<std::int32_t>(0x3c730-sites[i]-5);std::memcpy(expected.data()+1,&delta,4);
  if(std::memcmp(reinterpret_cast<const void*>(base+sites[i]),expected.data(),5))throw std::runtime_error("DTO converter call differs");
  hooks.push_back({"dto_unicode_"+std::to_string(i),sites[i],expected,HookKind::inline_hook,entries[i]});
 }
 nativeBase=base;for(unsigned i=0;i<5;++i)returns[i]=base+sites[i]+5;
 return hooks;
}
}
