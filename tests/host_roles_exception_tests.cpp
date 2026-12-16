#include "fixes/multiplayer_host_roles/module.hpp"
#include <windows.h>
#include <cstring>
#include <array>
#include <iostream>
#include <stdexcept>
using byte=unsigned char;byte* rise;byte* net;unsigned mode,host_calls,assign_calls,destroyed;
template<class T>T& at(void* p,unsigned o){return *reinterpret_cast<T*>(static_cast<byte*>(p)+o);}
void require(bool b){if(!b)throw std::runtime_error("host role exception test failed");}
void jump(byte* image,unsigned r,void* target){image[r]=0xe9;at<unsigned>(image,r+1)=unsigned(reinterpret_cast<uintptr_t>(target)-reinterpret_cast<uintptr_t>(image+r+5));}
void __fastcall host(void*,void*,void*){++host_calls;if(mode==1)throw 101;}
void* __fastcall assign(void* out,void*,void* src){++assign_calls;if(mode==2)throw 102;std::memcpy(out,src,0xd0);return out;}
struct Guard{~Guard(){++destroyed;}};
__declspec(noinline) void invoke(void* dest,void* src){Guard g;reinterpret_cast<void*(__thiscall*)(void*,void*)>(rise+0x4ac5d)(dest,src);}
void verify_supported_identities() {
 const std::array hashes{rf::ee2024_hash
#ifdef RONMODBASE_EE2024_LAA_IDENTITY_V1
  , rf::ee2024_laa_hash
#endif
 };
 for (const auto* hash : hashes) {
  const rf::BuildIdentity known{hash, rf::ee2024_guid, 1, IMAGE_FILE_MACHINE_I386};
  require(rf::multiplayer_host_roles::supported_rise(known));
  for (int fault = 0; fault < 4; ++fault) {
   auto bad = known;
   if (fault == 0) bad.machine = 0;
   if (fault == 1) bad.sha256 = std::string(64, '0');
   if (fault == 2) bad.guid = "wrong";
   if (fault == 3) ++bad.age;
   require(!rf::multiplayer_host_roles::supported_rise(bad));
  }
 }
}
int main(){
 verify_supported_identities();
 SetErrorMode(SEM_FAILCRITICALERRORS|SEM_NOGPFAULTERRORBOX);
 rise=static_cast<byte*>(VirtualAlloc(nullptr,0x600000,MEM_COMMIT|MEM_RESERVE,PAGE_EXECUTE_READWRITE));
 net=static_cast<byte*>(VirtualAlloc(nullptr,0x30000,MEM_COMMIT|MEM_RESERVE,PAGE_EXECUTE_READWRITE));require(rise&&net);
 // Synthetic caller establishes the same CALL-site stack and frame layout.
 const byte caller[]={0x55,0x8b,0xec,0xff,0x75,0x08,0xe8,0x48,0x09,0,0,0x8b,0xe5,0x5d,0xc2,0x04,0};
 std::memcpy(rise+0x4ac5d,caller,sizeof(caller));
 jump(rise,0x4b5b0,reinterpret_cast<void*>(assign));jump(net,0x19540,reinterpret_cast<void*>(host));
 rf::HookManager manager(rise,0x600000);auto requests=rf::multiplayer_host_roles::rise_hooks_at(reinterpret_cast<uintptr_t>(rise),reinterpret_cast<uintptr_t>(net));manager.install("roles",requests);
 unsigned cases=0;
 for(bool changed:{false,true})for(mode=0;mode<3;++mode){
  byte sys[0x400]{},dto[0xd0]{};at<unsigned>(sys,0xe8)=1;at<unsigned>(sys,0xf8)=1;at<unsigned>(sys,0xfc)=7;
  at<unsigned>(dto,0x18)=changed?2:1;at<unsigned>(dto,0x28)=1;at<unsigned>(dto,0x2c)=7;
  host_calls=assign_calls=destroyed=0;int caught=0;
  try{invoke(sys+0xd0,dto);}catch(int value){caught=value;}
  require(destroyed==1&&host_calls==unsigned(changed));
  require(assign_calls==unsigned(!(changed&&mode==1)));
  require(caught==(changed&&mode==1?101:mode==2?102:0));
  require(at<unsigned>(sys,0xe8)==unsigned(caught?1:changed?2:1));++cases;
 }
 manager.remove("roles");require(std::memcmp(rise+0x4ac5d,caller,sizeof(caller))==0);
 VirtualFree(rise,0,MEM_RELEASE);VirtualFree(net,0,MEM_RELEASE);
 std::cout<<"PASS actual publication hook exception propagation: cases="<<cases<<" caller_guards_destroyed=6 signature_restored=1\n";
 std::cout<<"LIMIT synthetic caller frame and throwing dependency adapters; not native game EH handler or allocator execution.\n";
}
