#include <windows.h>
#include "game/ee2024/build.hpp"
#include <iostream>
#ifdef TEST_INVITATION_INTENT
#include "fixes/multiplayer_invitation_completion/native_intent.hpp"
#endif
#include <cstring>
#include "fixes/multiplayer_text_codec/native_update_registration.hpp"
#include <stdexcept>
#ifdef TEST_CLEAR_COMPOSED
#include "fixes/multiplayer_creation_attempt/native.hpp"
#endif
using byte=unsigned char;
template<class T>T& at(void*p,unsigned o){return *reinterpret_cast<T*>(static_cast<byte*>(p)+o);}
void check(bool b,const char*s){if(!b)throw std::runtime_error(s);}
unsigned sdkCalls=0;void* sdkToken=nullptr;bool rejectSdk=false;
long __stdcall sdkStub(void*,void*,void* lobby,void*,void* token){
 check(lobby!=nullptr,"invitation owner submission");++sdkCalls;sdkToken=token;
 return rejectSdk?static_cast<long>(0x8007000eUL):0;
}
void patchPointer(void* address,void* value){DWORD old,tmp;check(VirtualProtect(address,4,PAGE_READWRITE,&old)!=0,"protect IAT");memcpy(address,&value,4);check(VirtualProtect(address,4,old,&tmp)!=0,"restore IAT protection");}
#ifdef TEST_CLEAR_COMPOSED
namespace creation=rf::multiplayer_creation_attempt;
struct ClearWitness final:creation::ClearBoundaryObserver {
 unsigned starts{},ends{},failed{};std::uintptr_t expected{};
 std::uint64_t clearing(std::uintptr_t proxy,std::uintptr_t) noexcept override {
  if(proxy!=expected)std::terminate();return ++starts;
 }
 void finished(std::uint64_t cookie,bool completed) noexcept override {
  if(cookie!=starts)std::terminate();++ends;if(!completed)++failed;
 }
};
void* __fastcall failAssign(void*,void*,const wchar_t*,unsigned){throw 713;}
void writeCode(byte* dst,const byte* src,unsigned n){DWORD old,tmp;check(VirtualProtect(dst,n,PAGE_EXECUTE_READWRITE,&old)!=0,"code protect");std::memcpy(dst,src,n);FlushInstructionCache(GetCurrentProcess(),dst,n);check(VirtualProtect(dst,n,old,&tmp)!=0,"restore code protect");}
#endif
int main(int argc,char**argv){try{
 check(argc==2,"path");SetErrorMode(SEM_FAILCRITICALERRORS|SEM_NOGPFAULTERRORBOX);
 auto path=std::filesystem::canonical(argv[1]);auto id=rf::inspect_binary(path);
 check(id.machine==IMAGE_FILE_MACHINE_I386&&id.sha256=="ec7a6c18f03c6d7463fc3d36b7f663ec23c1477225d46b202b29756ef7554abc"&&id.guid=="d36f6bf3-9aa0-4388-895e-f3e8f776e191"&&id.age==1,"identity");
 auto b=reinterpret_cast<byte*>(LoadLibraryExW(path.c_str(),nullptr,LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR|LOAD_LIBRARY_SEARCH_DEFAULT_DIRS));check(b,"load");
#ifdef TEST_INVITATION_INTENT
 rf::HookManager hooks(b,id.image_size);
 hooks.install("invitation-intent",rf::multiplayer_invitation_completion::intent_hooks_at(reinterpret_cast<uintptr_t>(b)));
#ifdef TEST_CLEAR_COMPOSED
 ClearWitness boundary;
 creation::set_clear_boundary_observer(&boundary);
 auto clearHooks=creation::event_hooks();
 hooks.install("existing-clear-entry",std::vector<rf::HookRequest>{clearHooks.at(1)});
#endif
#endif
 for(unsigned mode=0;mode<4;++mode){
  alignas(8) byte proxy[0x500]{};auto lobby=proxy+0xa0;
  reinterpret_cast<void*(__thiscall*)(void*)>(b+0xb830)(lobby);
  // Constructor host is INVALID_USER; normalize its verified inline string
  // so mode3 actually reaches the empty-member check.
  check(at<unsigned>(proxy,0x1e8)==15,"native inline host capacity");
  proxy[0x1d4]=0;at<unsigned>(proxy,0x1e4)=0;
  at<const char*>(proxy,0x478)=mode==2?"different-owner":"";
  proxy[0x498]=mode==0;proxy[0x499]=mode!=1;
  reinterpret_cast<void(__thiscall*)(void*)>(b+0x37880)(proxy);
#ifdef TEST_INVITATION_INTENT
  check(proxy[0x499]==(mode==0||mode==3),"candidate preserves missing-member intent only");
#else
  check(proxy[0x499]==(mode==0),"native dirty flag result");
#endif
  check(proxy[0x498]==(mode==0),"early exit never starts update");
  check(at<unsigned>(proxy,0x474)==0,"no Update call/version increment");
  reinterpret_cast<void(__thiscall*)(void*)>(b+0xbb20)(lobby);
  std::cout<<"PASS invitation mode="<<mode<<" dirty="<<unsigned(proxy[0x499])<<" no-submission\n";
 }
 // Exact native callback vtable slot2 is RVA38190. It must not reschedule on
 // either success or failure; this records vanilla behavior, not desired behavior.
 for(long hr:{0L,static_cast<long>(0x8007000eUL),static_cast<long>(0x80040201UL)}){
  alignas(8) byte proxy[0x500]{},callback[8]{};
  at<void*>(callback,0)=b+0x9c5e8;at<void*>(callback,4)=proxy;
  check(at<void*>(b,0x9c5f0)==b+0x38190,"native callback slot identity");
  reinterpret_cast<void(__thiscall*)(void*,long*)>(b+0x38190)(callback,&hr);
  check(proxy[0x499]==0,"native completion does not restore dirty flag");
  std::cout<<"PASS invitation callback HRESULT="<<std::hex<<static_cast<unsigned long>(hr)<<" dirty=0\n";
 }
 // Lifecycle evidence: full native proxy object, initialized exactly as service's
 // zeroed storage; no actual SDK handles. Null cache refresh is local only.
 for(unsigned branch=0;branch<3;++branch)for(unsigned dirty=0;dirty<2;++dirty){
  alignas(8) byte proxy[0x500]{};
  reinterpret_cast<void*(__thiscall*)(void*)>(b+0x139d0)(proxy);
  auto game=reinterpret_cast<void*>(0x1111),chat=reinterpret_cast<void*>(0x2222);
  at<void*>(proxy,0x46c)=game;at<void*>(proxy,0x470)=chat;
  proxy[0x498]=1;proxy[0x499]=static_cast<byte>(dirty);at<unsigned>(proxy,0x474)=9;
  reinterpret_cast<void*(__thiscall*)(void*,const wchar_t*,unsigned)>(b+0x7b70)(proxy+0x480,L"1234567",7);
  auto cleared=branch==0?game:branch==1?chat:reinterpret_cast<void*>(0x3333);
#ifdef TEST_CLEAR_COMPOSED
  boundary.expected=reinterpret_cast<uintptr_t>(proxy);const auto starts=boundary.starts;
#endif
  reinterpret_cast<void(__thiscall*)(void*,void*)>(b+0x372f0)(proxy,cleared);
#ifdef TEST_CLEAR_COMPOSED
  check(boundary.starts==starts+1&&boundary.ends==boundary.starts&&boundary.failed==0,"existing clear observer acknowledges normal game/chat/unrelated paths");
#endif
#ifdef TEST_INVITATION_INTENT
  check(proxy[0x499]==(branch==0?0:dirty),"only successful game clear discards intent");
#else
  check(proxy[0x499]==dirty,"native clear preserves invitation dirty flag");
#endif
  check(proxy[0x498]==(branch!=0),"only game clear resets updating");
  check(at<unsigned>(proxy,0x474)==(branch==0?0u:9u),"only game clear resets version");
  check(at<void*>(proxy,0x46c)==(branch==0?nullptr:game),"game handle reset scope");
  check(at<void*>(proxy,0x470)==(branch==1?nullptr:chat),"chat handle reset scope");
  auto size=at<unsigned>(proxy,0x490);
  check(size==(branch==0?at<unsigned>(b,0xc382c):7u),"invitation reset scope");
  auto value=at<unsigned>(proxy,0x494)<8?reinterpret_cast<wchar_t*>(proxy+0x480):at<wchar_t*>(proxy,0x480);
  auto expected=branch==0?(at<unsigned>(b,0xc3830)<8?reinterpret_cast<wchar_t*>(b+0xc381c):at<wchar_t*>(b,0xc381c)):L"1234567";
  check(std::wstring_view(value,size)==std::wstring_view(expected,size),"native invitation value after reset");
  reinterpret_cast<void(__thiscall*)(void*)>(b+0x13c30)(proxy);
  std::cout<<"PASS clear branch="<<branch<<" dirty="<<dirty<<" native-constructor-destructor\n";
 }
#ifdef TEST_CLEAR_COMPOSED
 // Inject only the invitation assignment failure; original cache clear and
 // handle/pending reset have already executed when this native call throws.
 {
  alignas(8) byte proxy[0x500]{};
  reinterpret_cast<void*(__thiscall*)(void*)>(b+0x139d0)(proxy);
  at<void*>(proxy,0x46c)=reinterpret_cast<void*>(0x1111);
  proxy[0x498]=1;proxy[0x499]=1;at<unsigned>(proxy,0x474)=9;
  boundary.expected=reinterpret_cast<uintptr_t>(proxy);
  const byte original[]{0xe8,0x22,0x08,0xfd,0xff};
  check(std::memcmp(b+0x37349,original,5)==0,"clear assignment call contract");
  byte fault[5]{0xe8};at<unsigned>(fault,1)=unsigned(reinterpret_cast<uintptr_t>(&failAssign)-reinterpret_cast<uintptr_t>(b+0x3734e));
  writeCode(b+0x37349,fault,5);bool caught=false;
  try{reinterpret_cast<void(__thiscall*)(void*,void*)>(b+0x372f0)(proxy,reinterpret_cast<void*>(0x1111));}
  catch(int value){caught=value==713;}
  catch(...){writeCode(b+0x37349,original,5);throw;}
  writeCode(b+0x37349,original,5);
  check(caught&&boundary.failed==1&&boundary.ends==boundary.starts,"partial native clear remains failed at shared boundary");
  check(!at<void*>(proxy,0x46c)&&!proxy[0x498]&&proxy[0x499]==1&&at<unsigned>(proxy,0x474)==9,"intent/version not acknowledged after throwing string assignment");
  reinterpret_cast<void(__thiscall*)(void*)>(b+0x13c30)(proxy);
 }
 creation::set_clear_boundary_observer(nullptr);
#endif
 // Full original invitation -> UpdateLobby -> SDK -> original completion chain.
 // The synthetic member is only borrowed by the native tree during this call.
 auto originalSdk=at<void*>(b,0x981d4);
 patchPointer(b+0x981d4,reinterpret_cast<void*>(&sdkStub));
 for(bool rejected:{false,true}){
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
  at<void*>(proxy,0x46c)=reinterpret_cast<void*>(1);lobby[0xd0]=0;proxy[0x499]=1;
  rejectSdk=rejected;sdkCalls=0;sdkToken=nullptr;
#ifdef TEST_INVITATION_INTENT
  at<void*>(head,0)=head;
  for(unsigned tick=0;tick<3;++tick)reinterpret_cast<void(__thiscall*)(void*)>(b+0x37880)(proxy);
  check(proxy[0x499]==1&&sdkCalls==0&&at<unsigned>(proxy,0x474)==0,"missing member keeps intent without sending");
  at<void*>(head,0)=node;
#else
  // A temporary cache prerequisite failure consumes the original intent.
  // Restore the prerequisite, then prove that later native ticks still do not send.
  for(unsigned guard=0;guard<2;++guard){
   proxy[0x499]=1;
   if(guard==0)at<const char*>(proxy,0x478)="different-owner";
   else at<void*>(head,0)=head;
   reinterpret_cast<void(__thiscall*)(void*)>(b+0x37880)(proxy);
   check(sdkCalls==0&&proxy[0x499]==0&&!proxy[0x498],"guard consumes invitation without SDK submission");
   at<const char*>(proxy,0x478)="";at<void*>(head,0)=node;
   for(unsigned tick=0;tick<3;++tick)reinterpret_cast<void(__thiscall*)(void*)>(b+0x37880)(proxy);
   check(sdkCalls==0&&at<unsigned>(proxy,0x474)==0,"restoring cache prerequisites cannot recover lost invitation intent");
   std::cout<<"PASS restored invitation guard="<<guard<<" three-ticks-no-submission\n";
  }
  // Explicit fresh intent is required to reach the original submission below.
  proxy[0x499]=1;
#endif
  reinterpret_cast<void(__thiscall*)(void*)>(b+0x37880)(proxy);
  check(sdkCalls==1&&sdkToken,"full invitation reaches SDK once");
  check(proxy[0x499]==0&&proxy[0x498]==!rejected,"submission consumes dirty flag even on rejection");
  check(at<unsigned>(proxy,0x474)==1,"exactly one native update version");
  reinterpret_cast<void(__thiscall*)(void*)>(b+0x37880)(proxy);
  check(sdkCalls==1,"subsequent invitation tick never retries");
  if(rejected){
   check(at<unsigned>(proxy,0x64)==0,"rejected callback detached");
   // Existing vanilla rejected-Update leak: fixture releases detached ownership.
   reinterpret_cast<void(__thiscall*)(void*)>(b+0xa870)(sdkToken);
   reinterpret_cast<void(__cdecl*)(void*,unsigned)>(b+0x864c6)(sdkToken,56);
  }else check(rf::multiplayer_text_codec::cancel_native_update_registration(reinterpret_cast<uintptr_t>(b),proxy+0x30,sdkToken),"fixture cancels accepted registration");
  at<void*>(head,0)=originalFirst;
  reinterpret_cast<void(__thiscall*)(void*)>(b+0x13c30)(proxy);
  std::cout<<"PASS full invitation rejected="<<rejected<<" sdk-calls=1 second-tick-no-retry\n";
 }
 patchPointer(b+0x981d4,originalSdk);
 return 0;
}catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}}
