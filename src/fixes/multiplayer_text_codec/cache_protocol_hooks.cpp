#include "cache_protocol_hooks.hpp"
#include <windows.h>
#include <unordered_set>
#include <stdexcept>
namespace rf::multiplayer_text_codec {
namespace {
SRWLOCK lock=SRWLOCK_INIT;
std::unordered_set<const void*> marked;
void (*beforePublication)();
void* originalCopy;void* originalDestroy;void* originalClear;void* originalReset;
struct Locked {
 Locked() noexcept {AcquireSRWLockExclusive(&lock);}
 ~Locked(){ReleaseSRWLockExclusive(&lock);}
};
const void* head(const void* map) noexcept {return *reinterpret_cast<const void* const*>(static_cast<const unsigned char*>(map)+4);}
void erase(const void* map) noexcept {Locked keep;marked.erase(head(map));}
void* __fastcall copy(void* destination,void*,const void* source){
 const bool inherit=native_cache_protocol_marked(source);
 auto result=reinterpret_cast<void*(__thiscall*)(void*,const void*)>(originalCopy)(destination,source);
 // Native construction is complete, but the caller has not taken ownership yet.
 // If publishing metadata fails, destroy that complete map before propagating.
 if(inherit)try{if(beforePublication)beforePublication();mark_native_cache_protocol(destination);}catch(...){
  erase(destination);reinterpret_cast<void(__thiscall*)(void*)>(originalDestroy)(destination);throw;
 }
 return result;
}
void __fastcall destroy(void* self,void*){
 erase(self);reinterpret_cast<void(__thiscall*)(void*)>(originalDestroy)(self);
}
void __fastcall clear(void* self,void*){
 erase(self);reinterpret_cast<void(__thiscall*)(void*)>(originalClear)(self);
}
void* __fastcall reset(void* self,void*,void* ignored){
 // Optimized global-empty assignment does not go through map clear on success.
 erase(static_cast<unsigned char*>(self)+0xd4);erase(static_cast<unsigned char*>(self)+0xf4);
 return reinterpret_cast<void*(__thiscall*)(void*,void*)>(originalReset)(self,ignored);
}
}
void mark_native_cache_protocol(const void* map){
 const auto identity=head(map);if(!identity)throw std::invalid_argument("Missing native map head");
 Locked keep;marked.insert(identity);
}
bool native_cache_protocol_marked(const void* map) noexcept {Locked keep;return marked.contains(head(map));}
std::size_t native_cache_protocol_count() noexcept {Locked keep;return marked.size();}
std::vector<HookRequest> cache_protocol_hooks_at(std::uintptr_t base,void (*before_copy_publication)()){
 if(!base||originalCopy||originalDestroy||originalClear||originalReset||native_cache_protocol_count())throw std::logic_error("Cache protocol tracking already active");
 beforePublication=before_copy_publication;
 return {
 {"cache_protocol_copy",0x6ee0,{0x55,0x8b,0xec,0x6a,0xff},HookKind::inline_hook,reinterpret_cast<void*>(copy),&originalCopy},
 {"cache_protocol_destroy",0x6290,{0x56,0x8b,0xf1,0x8b,0x46,0x0c},HookKind::inline_hook,reinterpret_cast<void*>(destroy),&originalDestroy},
 {"cache_protocol_clear",0x7030,{0x56,0x8b,0xf1,0x8b,0x4e,0x08},HookKind::inline_hook,reinterpret_cast<void*>(clear),&originalClear},
 {"cache_protocol_reset",0xc3b0,{0x55,0x8b,0xec,0x6a,0xff},HookKind::inline_hook,reinterpret_cast<void*>(reset),&originalReset}
 };
}
}
