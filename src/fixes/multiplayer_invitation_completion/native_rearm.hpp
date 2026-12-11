#pragma once
#include "fixes/multiplayer_update_completion/native_access.hpp"
namespace rf::multiplayer_invitation_completion {
// Same owning-thread, live-proxy contract as the existing Update NativeAccess.
struct NativeRearm {
 using Access=multiplayer_update_completion::NativeAccess;
 struct Snapshot {std::uintptr_t handle;bool busy,dirty,host,member;};
 static Snapshot inspect(std::uint32_t proxy){
  Snapshot s{Access::field<std::uint32_t>(proxy,0x46c),Access::field<unsigned char>(proxy,0x498)!=0,Access::field<unsigned char>(proxy,0x499)!=0,false,false};
  if(!s.handle||s.busy||s.dirty)return s;
  if(proxy>UINT32_MAX-0x1d4)throw std::runtime_error("invitation host address overflow");
  auto host=multiplayer_start_attempt::read_native_string<char>(proxy+0x1d4,Access::read,4096);
  if(!host)throw std::runtime_error("unreadable invitation host");
  auto self=Access::field<std::uint32_t>(proxy,0x478);std::string id;
  for(unsigned i=0;;++i){
   if(i>=4096)throw std::runtime_error("invitation identity read budget exhausted");
   auto c=Access::field<char>(self,i);if(!c)break;id.push_back(c);
  }
  s.host=*host==id;
  if(s.host)s.member=multiplayer_update_completion::member_version(proxy,Access::read).has_value();
  return s;
 }
 static void mark(std::uint32_t proxy,std::uintptr_t handle){
  if(!handle||Access::field<std::uint32_t>(proxy,0x46c)!=handle||Access::field<unsigned char>(proxy,0x498)||Access::field<unsigned char>(proxy,0x499))
   throw std::runtime_error("invitation state changed before rearm");
  const unsigned char one=1;SIZE_T written{};
  if(proxy>UINT32_MAX-0x499||!WriteProcessMemory(GetCurrentProcess(),reinterpret_cast<void*>(proxy+0x499),&one,1,&written)||written!=1)
   throw std::runtime_error("cannot rearm invitation");
 }
};
}
