#include <windows.h>
#include "game/ee2024/build.hpp"
#include <iostream>
#include "fixes/multiplayer_update_completion/lifetime.hpp"
#include <cstring>
#include "fixes/multiplayer_text_codec/native_update_registration.hpp"
#include <stdexcept>
#include "fixes/multiplayer_context_retention/module.hpp"
using byte=unsigned char;
template<class T>T& at(void*p,unsigned o){return *reinterpret_cast<T*>(static_cast<byte*>(p)+o);}
void check(bool b,const char*s){if(!b)throw std::runtime_error(s);}
unsigned sdkCalls=0;void* sdkToken=nullptr;bool rejectSdk=false;std::string submittedInvitation;
long __stdcall sdkStub(void*,void*,void* lobby,void*,void* token){
 check(lobby!=nullptr,"invitation owner submission");++sdkCalls;sdkToken=token;
 submittedInvitation.clear();auto keys=at<char**>(lobby,0x14),values=at<char**>(lobby,0x18);
 for(unsigned i=0;i<at<unsigned>(lobby,0x10);++i)if(std::string_view(keys[i])=="string_key5")submittedInvitation=values[i];
 return rejectSdk?static_cast<long>(0x8007000eUL):0;
}
void patchPointer(void* address,void* value){DWORD old,tmp;check(VirtualProtect(address,4,PAGE_READWRITE,&old)!=0,"protect IAT");memcpy(address,&value,4);check(VirtualProtect(address,4,old,&tmp)!=0,"restore IAT protection");}
void* originalInvitationResult=nullptr;unsigned delivered=0;
void __fastcall invitationResult(void* self,void*,long* hr){++delivered;reinterpret_cast<void(__thiscall*)(void*,long*)>(originalInvitationResult)(self,hr);}
int main(int argc,char**argv){try{
 check(argc==2,"path");SetErrorMode(SEM_FAILCRITICALERRORS|SEM_NOGPFAULTERRORBOX);
 auto path=std::filesystem::canonical(argv[1]);auto id=rf::inspect_binary(path);
 check(id.machine==IMAGE_FILE_MACHINE_I386&&id.sha256=="ec7a6c18f03c6d7463fc3d36b7f663ec23c1477225d46b202b29756ef7554abc"&&id.guid=="d36f6bf3-9aa0-4388-895e-f3e8f776e191"&&id.age==1,"identity");
 auto b=reinterpret_cast<byte*>(LoadLibraryExW(path.c_str(),nullptr,LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR|LOAD_LIBRARY_SEARCH_DEFAULT_DIRS));check(b,"load");
 // Full original invitation -> UpdateLobby -> SDK -> original completion chain.
 // The synthetic member is only borrowed by the native tree during this call.
 auto originalSdk=at<void*>(b,0x981d4);
 patchPointer(b+0x981d4,reinterpret_cast<void*>(&sdkStub));
 namespace up=rf::multiplayer_update_completion;
 up::Observer observer(reinterpret_cast<unsigned>(b),up::retain_native,up::Observer::system_clock,nullptr);
 up::prepare_native(reinterpret_cast<uintptr_t>(b),&observer);up::prepare_lifetime(&observer);
 rf::HookManager manager(b,id.image_size);auto hooks=up::native_hooks();hooks.pop_back();manager.install("update",hooks);
 auto lh=up::lifetime_hooks();manager.install("increment",std::vector<rf::HookRequest>{lh.at(6)});
 manager.install("invitation-witness",std::vector<rf::HookRequest>{{"invitation-result",0x38190,{0x55,0x8b,0xec,0x6a,0xff},rf::HookKind::inline_hook,reinterpret_cast<void*>(&invitationResult),&originalInvitationResult}});
 manager.install("retention",rf::multiplayer_context_retention::hooks_at(reinterpret_cast<uintptr_t>(b)));
 for(bool futureFirst:{false,true}){
  alignas(8) byte proxy[0x500]{},node[0x108]{};
  reinterpret_cast<void*(__thiscall*)(void*)>(b+0x139d0)(proxy);
  auto lobby=proxy+0xa0;
  // Replace the global invalid-lobby sentinel with a default local DTO whose
  // ID remains consistent when native Update copies/rebuilds the lobby.
  reinterpret_cast<void(__thiscall*)(void*)>(b+0xbb20)(lobby);
  reinterpret_cast<void*(__thiscall*)(void*)>(b+0xb830)(lobby);
  auto head=at<byte*>(proxy,0x1b4);auto originalFirst=at<void*>(head,0);
  at<void*>(head,0)=node;
  for(unsigned o:{0u,4u,8u})at<void*>(node,o)=head;
  for(unsigned o:{0x94u,0xacu,0xc4u,0xdcu})at<unsigned>(node,o+20)=15;
  check(at<unsigned>(proxy,0x1e8)<16,"fixture host uses inline native string");
  proxy[0x1d4]=0;at<unsigned>(proxy,0x1e4)=0;
  at<const char*>(proxy,0x478)="";at<const char*>(proxy,0x47c)="title_player_account";
  auto address=reinterpret_cast<unsigned>(proxy);observer.constructed(address);auto epoch=observer.begin(address);check(epoch.has_value(),"begin epoch");
  at<void*>(proxy,0x46c)=reinterpret_cast<void*>(1);observer.returned(address,*epoch,0);lobby[0xd0]=0;proxy[0x499]=1;
  reinterpret_cast<void*(__thiscall*)(void*,const wchar_t*,unsigned)>(b+0x7b70)(proxy+0x480,L"111",3);
  rejectSdk=false;sdkCalls=0;sdkToken=nullptr;delivered=0;
  reinterpret_cast<void(__thiscall*)(void*)>(b+0x37880)(proxy);
  check(sdkCalls==1&&sdkToken&&observer.healthy()&&submittedInvitation=="111","invitation submission bound to observer");
  auto firstToken=sdkToken;
  // This test isolates list ordering, not game-level admission. Force a second
  // registration through the same native entry so both nodes have native ownership.
  proxy[0x498]=0;proxy[0x499]=1;
  reinterpret_cast<void(__thiscall*)(void*)>(b+0x37880)(proxy);
  auto secondToken=sdkToken;check(sdkCalls==2&&firstToken!=secondToken,"two native registrations");
  constexpr unsigned long long future=0x7fffffffffffffffULL;
  at<unsigned long long>(firstToken,0x30)=futureFirst?future:0;
  at<unsigned long long>(secondToken,0x30)=futureFirst?0:future;
  reinterpret_cast<void(__thiscall*)(void*)>(b+0x39170)(proxy+0x30);
  check(delivered==unsigned(!futureFirst),"timeout scan stops at first unexpired node");
  check(at<unsigned>(proxy,0x64)==(futureFirst?2u:1u),"only expired list prefix detached");
  // Retention keeps each context address reserved even after its function died.
  // Only edit the still-live context and expire the remaining prefix.
  at<unsigned long long>(futureFirst?firstToken:secondToken,0x30)=0;
  reinterpret_cast<void(__thiscall*)(void*)>(b+0x39170)(proxy+0x30);
  check(delivered==2&&at<unsigned>(proxy,0x64)==0&&observer.healthy(),"remaining native timeouts released");
  reinterpret_cast<void(__cdecl*)(void*,unsigned)>(b+0x864c6)(firstToken,56);
  reinterpret_cast<void(__cdecl*)(void*,unsigned)>(b+0x864c6)(secondToken,56);
  observer.destructed(address);check(observer.healthy(),"observer teardown");
  at<void*>(head,0)=originalFirst;
  reinterpret_cast<void(__thiscall*)(void*)>(b+0x13c30)(proxy);
  std::cout<<"PASS native timeout prefix future-first="<<futureFirst<<" delivered-total=2 registrations=0\n";
 }
 patchPointer(b+0x981d4,originalSdk);
 return 0;
}catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}}
