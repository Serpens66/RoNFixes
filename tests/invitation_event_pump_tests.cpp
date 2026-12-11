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
void* originalInvitationResult=nullptr;unsigned delivered=0;long lastResult=0;
void* eventArray[1]{};unsigned finishes=0;
long __stdcall startEvents(void*,unsigned* count,void*** events){*count=1;*events=eventArray;return 0;}
long __stdcall finishEvents(void*,unsigned count,void** events){check(count==1&&events==eventArray,"SDK batch returned intact");++finishes;return 0;}
void __fastcall skipKick(void*,void*){}
void __fastcall invitationResult(void* self,void*,long* hr){++delivered;lastResult=*hr;reinterpret_cast<void(__thiscall*)(void*,long*)>(originalInvitationResult)(self,hr);}
int main(int argc,char**argv){try{
 check(argc==2,"path");SetErrorMode(SEM_FAILCRITICALERRORS|SEM_NOGPFAULTERRORBOX);
 auto path=std::filesystem::canonical(argv[1]);auto id=rf::inspect_binary(path);
 check(id.machine==IMAGE_FILE_MACHINE_I386&&id.sha256=="ec7a6c18f03c6d7463fc3d36b7f663ec23c1477225d46b202b29756ef7554abc"&&id.guid=="d36f6bf3-9aa0-4388-895e-f3e8f776e191"&&id.age==1,"identity");
 auto b=reinterpret_cast<byte*>(LoadLibraryExW(path.c_str(),nullptr,LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR|LOAD_LIBRARY_SEARCH_DEFAULT_DIRS));check(b,"load");
 // Full original invitation -> UpdateLobby -> SDK -> original completion chain.
 // The synthetic member is only borrowed by the native tree during this call.
 auto originalSdk=at<void*>(b,0x981d4);
 patchPointer(b+0x981d4,reinterpret_cast<void*>(&sdkStub));
 auto originalStart=at<void*>(b,0x981b8),originalFinish=at<void*>(b,0x981b0);
 patchPointer(b+0x981b8,reinterpret_cast<void*>(&startEvents));patchPointer(b+0x981b0,reinterpret_cast<void*>(&finishEvents));
 namespace up=rf::multiplayer_update_completion;
 up::Observer observer(reinterpret_cast<unsigned>(b),up::retain_native,up::Observer::system_clock,nullptr);
 up::prepare_native(reinterpret_cast<uintptr_t>(b),&observer);up::prepare_lifetime(&observer);
 rf::HookManager manager(b,id.image_size);auto hooks=up::native_hooks();hooks.pop_back();manager.install("update",hooks);
 auto lh=up::lifetime_hooks();manager.install("increment",std::vector<rf::HookRequest>{lh.at(6)});
 manager.install("invitation-witness",std::vector<rf::HookRequest>{{"invitation-result",0x38190,{0x55,0x8b,0xec,0x6a,0xff},rf::HookKind::inline_hook,reinterpret_cast<void*>(&invitationResult),&originalInvitationResult}});
 manager.install("retention",rf::multiplayer_context_retention::hooks_at(reinterpret_cast<uintptr_t>(b)));
 manager.install("fixture-kick",std::vector<rf::HookRequest>{{"skip-unrelated-kick",0x35f90,{0x53,0x8b,0xdc,0x83,0xec,0x08},rf::HookKind::inline_hook,reinterpret_cast<void*>(&skipKick)}});
 for(unsigned mode=0;mode<3;++mode)for(long failure:{static_cast<long>(0x8007000eUL),static_cast<long>(0x80040201UL),0L}){
  if(failure==0&&mode!=2)continue;
  const bool stale=mode==1,expired=mode==2;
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
  if(stale){
   // Same pointer AND same SDK handle, new epoch: handle equality alone is insufficient.
   observer.retiring(address);auto next=observer.begin(address);check(next.has_value(),"replacement epoch");observer.returned(address,*next,0);
  }
  if(expired){
   at<unsigned long long>(firstToken,0x30)=0;
   reinterpret_cast<void(__thiscall*)(void*)>(b+0x39170)(proxy+0x30);
   check(delivered==1&&static_cast<unsigned long>(lastResult)==0x80040201UL,"native timeout delivered first");
  }
  alignas(8) byte event[32]{};at<unsigned>(event,0)=8;at<long>(event,4)=failure;
  at<void*>(event,8)=reinterpret_cast<void*>(1);at<void*>(event,0x14)=firstToken;
  eventArray[0]=event;finishes=0;
  reinterpret_cast<void(__thiscall*)(void*)>(b+0x31500)(proxy);
  check(observer.healthy()&&delivered==unsigned(!stale),"pump delivers current or preserves earlier timeout");
  check(finishes==1&&at<unsigned>(proxy,0x64)==0,"pump finishes batch and registration absent");
  check(proxy[0x498]==stale&&proxy[0x499]==0,"pump pending and dirty state");
  if(!stale)check(lastResult==(expired?static_cast<long>(0x80040201UL):failure),"late SDK result is lost after timeout");
  reinterpret_cast<void(__thiscall*)(void*)>(b+0x31500)(proxy);
  check(finishes==2&&delivered==unsigned(!stale),"duplicate SDK event has no registered receiver");
  if(expired){
   // Test knows no real SDK can reference this token again; runtime retains it.
   reinterpret_cast<void(__cdecl*)(void*,unsigned)>(b+0x864c6)(firstToken,56);
  }
  observer.destructed(address);check(observer.healthy(),"observer teardown");
  at<void*>(head,0)=originalFirst;
  reinterpret_cast<void(__thiscall*)(void*)>(b+0x13c30)(proxy);
  std::cout<<"PASS invitation event-pump mode="<<mode<<" stale="<<stale<<" error="<<std::hex<<static_cast<unsigned long>(failure)<<" delivered="<<delivered<<" duplicate-suppressed=1\n";
 }
 patchPointer(b+0x981b8,originalStart);patchPointer(b+0x981b0,originalFinish);
 patchPointer(b+0x981d4,originalSdk);
 return 0;
}catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}}
