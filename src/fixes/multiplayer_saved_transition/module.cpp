#include "module.hpp"
#include "contract.hpp"
#include <windows.h>
#include <cstring>
#include <stdexcept>
namespace rf::multiplayer_saved_transition {
namespace {
std::uintptr_t module_base;
std::uintptr_t ptr(std::uintptr_t at){return *reinterpret_cast<const std::uintptr_t*>(at);}
bool game_event(const safetyhook::Context& c){
 auto proxy=ptr(c.ebp-0x2d8),event=ptr(c.ebp-0x2d4);
 return ptr(event+4)==ptr(proxy+0x46c);
}
void inspect_transition(safetyhook::Context& c){
 // Retain updatingUser for the callback, but do not use it as the host role.
 if(game_event(c))c.eax&=~0xffu;
}
bool known_client(const safetyhook::Context& c){
 __try {
  auto proxy=ptr(c.ebp-0x2d8),lobby=ptr(c.ebp-0x2d0),host=lobby+0x134;
  auto n=ptr(host+16),capacity=ptr(host+20);
  const auto self=reinterpret_cast<const char*>(ptr(proxy+0x478));
  if(!n||n>capacity||!self||!*self)return false;
  const auto owner=reinterpret_cast<const char*>(capacity>15?ptr(host):host);
  if(!owner)return false;
  return std::strlen(self)!=n||std::memcmp(self,owner,n)!=0;
 } __except(EXCEPTION_EXECUTE_HANDLER){return false;}
}
void preserve_host_data(safetyhook::Context& c){
 // Use the role after the one original cache refresh; an absent identity cannot authorize deletion.
 if(game_event(c)&&!known_client(c))c.eip=module_base+0x36fde;
}
}
std::vector<HookRequest> hooks_at(std::uintptr_t base){
 if(std::memcmp(reinterpret_cast<void*>(base+0x36e45),decision_body,sizeof(decision_body))||
    std::memcmp(reinterpret_cast<void*>(base+0x36fd1),self_body,sizeof(self_body)))
  throw std::runtime_error("Saved-game transition contract differs");
 module_base=base;
 return {{"inspect_saved_transition",0x36e45,{0x84,0xc0,0x0f,0x85,0x84,0x01,0,0},HookKind::mid_hook,reinterpret_cast<void*>(inspect_transition)},
         {"preserve_saved_host_data",0x36e83,{0x8b,0xb5,0x28,0xfd,0xff,0xff},HookKind::mid_hook,reinterpret_cast<void*>(preserve_host_data)}};
}
}
