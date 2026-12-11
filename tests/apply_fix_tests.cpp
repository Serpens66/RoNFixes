#include "core/module.hpp"
#include <windows.h>
namespace rf::multiplayer_apply { std::vector<rf::HookRequest> hooks_at(std::uintptr_t); }
#include <array>
#include <cstring>
#include <iostream>
unsigned char disabled;
int main() {
#include "apply-original.inc"
 auto code=(unsigned char*)VirtualAlloc(nullptr,4096,MEM_COMMIT|MEM_RESERVE,PAGE_EXECUTE_READWRITE);
 if(!code) return 2;
 memcpy(code,bytes,sizeof(bytes));
 // Replace only the UI-effect block. All native condition branches remain intact.
 unsigned char probe[]={0xc6,0x05,0,0,0,0,1,0xe9,0,0,0,0};
 auto target=(unsigned long)&disabled; memcpy(probe+2,&target,4);
 long relative=0x7e-(0x45+sizeof(probe)); memcpy(probe+8,&relative,4);
 memcpy(code+0x45,probe,sizeof(probe)); FlushInstructionCache(GetCurrentProcess(),code,131);
 std::array<unsigned char,0x3400> state{};
 unsigned cases=0,contradictions=0;
 rf::HookManager manager(code,4096);
 auto hooks=rf::multiplayer_apply::hooks_at(reinterpret_cast<std::uintptr_t>(code)-0x1ae860);
 hooks[0].rva-=0x1ae860;
 auto first=code[0x28]; code[0x28]^=1;
 bool rejected=false;
 try { manager.install("bad",hooks); } catch(const std::exception&) { rejected=true; }
 code[0x28]=first;
 if(!rejected || manager.count()) return 6;
 for(unsigned pass=0;pass<2;++pass) {
 if(pass) manager.install("apply",hooks);
 contradictions=0; cases=0;
 for(unsigned mask=0;mask<512;++mask) for(int slot=0;slot<8;++slot) {
  state.fill(0); for(int i=0;i<9;++i) state[0x33ac+i]=(mask>>i)&1;
  disabled=0;
  reinterpret_cast<void(__fastcall*)(void*,void*,int)>(code)(state.data(),nullptr,slot);
  for(int i=0;i<9;++i) if(state[0x33ac+i]!=(i==slot ? 0:((mask>>i)&1))) return 7;
  bool touched=(mask&(1u<<slot))!=0;
  unsigned remaining=(mask&255)&~(1u<<slot); bool game=(mask&256)!=0;
  bool vanilla=touched && (!remaining || !game);
  if((!pass && bool(disabled)!=vanilla) || state[0x33ac+slot]!=0) {std::cerr<<"native branch mismatch"; return 3;}
  bool required=touched && !remaining && !game;
  if(bool(disabled)!=required) ++contradictions;
  ++cases;
 }
 for(int slot : {-1,8,2147483647}) {
  state.fill(0); state[0x33ac]=1; state[0x33b4]=1; auto before=state; disabled=0;
  reinterpret_cast<void(__fastcall*)(void*,void*,int)>(code)(state.data(),nullptr,slot);
  if(state!=before || disabled) return 8;
 }
 if(contradictions!=(pass ? 0u:1024u)) return 4;
 if(pass) manager.remove("apply");
 std::cout<<"pass="<<pass<<" cases="<<cases<<" incorrect="<<contradictions<<"\n";
 }
 if(std::memcmp(code+0x28,bytes+0x28,7)) return 5;
 VirtualFree(code,0,MEM_RELEASE);
 std::cout<<"Native cases="<<cases<<" incorrect disables="<<contradictions<<"; external UI calls replaced; no game process executed\n";
 return 0;
}
