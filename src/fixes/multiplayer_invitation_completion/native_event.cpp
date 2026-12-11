#include "native_event.hpp"
#include <windows.h>
#include <intrin.h>
#include <cstring>
#include <stdexcept>
namespace rf::multiplayer_invitation_completion {
namespace {
std::uintptr_t moduleBase{};EventObserver* target{};
struct Environment {
 alignas(16) unsigned char floating[512];DWORD error=GetLastError();
 Environment(){_fxsave(floating);}~Environment(){SetLastError(error);_fxrstor(floating);}
};
template<class T>T field(const unsigned char* p,unsigned offset){T v;std::memcpy(&v,p+offset,sizeof(v));return v;}
void terminal(safetyhook::Context& context){
 Environment keep;
 const auto event=reinterpret_cast<const unsigned char*>(context.edi);
 // This site is exclusive to the deferred PostUpdate(type8) event path.
 if(field<std::uint32_t>(event,0)!=8)return;
 target->completed({context.esi,field<std::uintptr_t>(event,0x14),
                    field<std::uintptr_t>(event,8),field<std::int32_t>(event,4)});
}
}
std::vector<HookRequest> terminal_event_hooks_at(std::uintptr_t base,EventObserver* observer){
 if(!base||!observer)throw std::invalid_argument("missing terminal event environment");
 if(moduleBase&&(moduleBase!=base||target!=observer))throw std::logic_error("terminal event environment already bound");
 moduleBase=base;target=observer;
 // ESI=Qloc, EDI=borrowed event. Replay context push and dispatcher address load.
 return {{"observe_terminal_update",0x31e06,{0xff,0x77,0x14,0x8d,0x4e,0x30},HookKind::mid_hook,reinterpret_cast<void*>(terminal)}};
}
}
