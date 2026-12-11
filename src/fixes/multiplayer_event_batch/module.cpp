#include "module.hpp"
#include <stdexcept>
namespace rf::multiplayer_event_batch {
namespace {
using Start=long(__stdcall*)(void*,unsigned*,void***);
using Finish=long(__stdcall*)(void*,unsigned,void**);
Start native_start;Finish native_finish;void* native_update;
using Pump=void(__fastcall*)(void*,void*);Pump inner_pump;
std::uintptr_t start_return,finish_return;
struct Batch;thread_local Batch* current;
struct Batch {
 Batch* previous=current;void* handle{};unsigned count{};void** events{};bool pending{};
 std::vector<void*> snapshot;
 Batch(){current=this;}
 ~Batch(){current=previous;}
 long close(){
  // Retire ownership before SDK callbacks can reenter. Never finish the same batch twice.
  pending=false;return native_finish(handle,count,events);
 }
 void close_preserving_exception() noexcept {
  try {if(close()<0)OutputDebugStringA("RoNFixes: exceptional PF batch completion returned failure.\n");}
  catch(...) {OutputDebugStringA("RoNFixes: exceptional PF batch completion threw; preserving original exception.\n");}
 }
};
void __fastcall update(void* self,void*){
 Batch batch;
 try {if(inner_pump)inner_pump(self,nullptr);else reinterpret_cast<void(__thiscall*)(void*)>(native_update)(self);}
 catch(...) {if(batch.pending)batch.close_preserving_exception();throw;}
}
long __stdcall begin(void* handle,unsigned* count,void*** events){
 const auto result=native_start(handle,count,events);
 if(result<0||!current)return result;
 auto& batch=*current;batch.handle=handle;batch.count=*count;batch.events=*events;batch.pending=true;
 try {
  // The SDK reuses this array on the next Start, including a nested Update.
  if(*count)batch.snapshot.assign(*events,*events+*count);
  batch.events=batch.snapshot.empty()?nullptr:batch.snapshot.data();*events=batch.events;
 }
 catch(...) {batch.close_preserving_exception();throw;}
 return result;
}
long __stdcall end(void* handle,unsigned count,void** events){
 if(current&&current->pending&&current->handle==handle&&current->count==count&&current->events==events)return current->close();
 return native_finish(handle,count,events);
}
__declspec(naked)void start_entry(){__asm {push dword ptr[start_return]
 jmp begin}}
__declspec(naked)void finish_entry(){__asm {push dword ptr[finish_return]
 jmp end}}
std::vector<std::uint8_t> indirect(std::uintptr_t address){std::vector<std::uint8_t> bytes{0xff,0x15};for(unsigned i=0;i<4;++i)bytes.push_back(static_cast<std::uint8_t>(address>>(8*i)));return bytes;}
}
bool supported(const BuildIdentity& i){return i.machine==IMAGE_FILE_MACHINE_I386&&i.sha256=="ec7a6c18f03c6d7463fc3d36b7f663ec23c1477225d46b202b29756ef7554abc"&&i.guid=="d36f6bf3-9aa0-4388-895e-f3e8f776e191"&&i.age==1;}
std::vector<HookRequest> hooks_at(std::uintptr_t b){
 inner_pump=nullptr;
 native_start=*reinterpret_cast<Start*>(b+0x981b8);native_finish=*reinterpret_cast<Finish*>(b+0x981b0);
 start_return=b+0x3155a;finish_return=b+0x31e7e;
 return {{"event_batch_scope",0x31500,{0x53,0x8b,0xdc,0x83,0xec,0x08},HookKind::inline_hook,reinterpret_cast<void*>(update),&native_update},
 {"event_batch_start",0x31554,indirect(b+0x981b8),HookKind::inline_hook,reinterpret_cast<void*>(start_entry)},
 {"event_batch_finish",0x31e78,indirect(b+0x981b0),HookKind::inline_hook,reinterpret_cast<void*>(finish_entry)}};
}
std::vector<HookRequest> composed_hooks_at(std::uintptr_t b,const HookRequest& pump){
 const std::vector<std::uint8_t> prologue{0x53,0x8b,0xdc,0x83,0xec,0x08};
 if(pump.name!="update_pump"||pump.rva!=0x31500||pump.expected!=prologue||pump.kind!=HookKind::inline_hook||!pump.destination||!pump.original_out)
  throw std::invalid_argument("unsupported update pump composition");
 auto result=hooks_at(b);
 // Keep the existing adapter's trampoline receiver. Its observer still runs only after native success.
 inner_pump=reinterpret_cast<Pump>(pump.destination);
 result[0].name="event_batch_update_pump";result[0].original_out=pump.original_out;
 return result;
}

}
