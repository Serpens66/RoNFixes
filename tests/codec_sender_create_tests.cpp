#include <windows.h>
#include "game/ee2024/build.hpp"
#include "fixes/multiplayer_text_codec/native_transport_writer.hpp"
#include "hooks/manager.hpp"
#include "fixes/multiplayer_text_codec/create_entry.hpp"
#include "fixes/multiplayer_text_codec/sender_hooks.hpp"
#include "fixes/multiplayer_text_codec/native_update_registration.hpp"
#include "fixes/multiplayer_callback_lifetime/rejected_create.hpp"
#include <unordered_map>
#include <set>
#include <iostream>
namespace c=rf::multiplayer_text_codec;
std::uintptr_t imageBase;
LONG WINAPI crash(EXCEPTION_POINTERS* p){auto c=p->ContextRecord;std::cerr<<"CRASH code="<<std::hex<<p->ExceptionRecord->ExceptionCode<<" eip="<<c->Eip<<" proxy-rva="<<c->Eip-imageBase<<" eax="<<c->Eax<<" ecx="<<c->Ecx<<" edx="<<c->Edx<<" esp="<<c->Esp<<"\n";return EXCEPTION_EXECUTE_HANDLER;}

using byte=unsigned char;
template<class T>T& at(void* p,unsigned o){return *reinterpret_cast<T*>(static_cast<byte*>(p)+o);}
void check(bool b,const char* msg){if(!b)throw std::runtime_error(msg);}
unsigned live,copies,destroys,notifications,publicHits,privateHits,registrations;
void registering(safetyhook::Context&){++registrations;}
bool failCopy=false,throwNotify=false;long notifiedResult=0;
void invoke(void*,void*);
void* nestedSelf;void* nestedArguments;unsigned nestedMode=0;bool insideNested=false;
void runNested(){
 if(!nestedMode||insideNested)return;
 insideNested=true;const auto old=at<unsigned>(nestedArguments,64);
 if(nestedMode==3)at<unsigned>(nestedArguments,64)=1;
 try{invoke(nestedSelf,nestedArguments);}catch(...){at<unsigned>(nestedArguments,64)=old;insideNested=false;throw;}
 at<unsigned>(nestedArguments,64)=old;insideNested=false;
}
struct Payload{void** table;unsigned heap;};
void* __fastcall copy(void* self,void*,void* storage){if(failCopy&&copies==1)throw std::bad_alloc();auto p=static_cast<Payload*>(self);auto target=p->heap?new Payload:static_cast<Payload*>(storage);*target=*p;++live;++copies;return target;}
void __fastcall destroy(void* self,void*,bool heap){check(heap==bool(static_cast<Payload*>(self)->heap),"callback storage");--live;++destroys;if(heap)delete static_cast<Payload*>(self);}
void __fastcall notify(void*,void*,long* result){++notifications;notifiedResult=*result;if(nestedMode==1)runNested();if(throwNotify)throw std::range_error("recipient exception");}
c::ArrayAllocator allocator;void* createAddress;void* freeOriginal;void*(__cdecl* allocateOriginal)(size_t);std::set<void*> arrays;
void __cdecl release(void* p){arrays.erase(p);reinterpret_cast<void(__cdecl*)(void*)>(freeOriginal)(p);}
void* __cdecl allocate(size_t n){auto p=allocateOriginal(n);if(p){try{arrays.insert(p);}catch(...){release(p);throw;}}return p;}
c::Properties* __fastcall publicWriter(c::Properties* out,void*,const void* map,int a,int b,int d,int type,const void* e,const void* f,const void* g,const void* h,int i){++publicHits;if(nestedMode>=2)runNested();return c::write_native_transport_public_arguments(out,map,a,b,d,type,e,f,g,h,i,c::TransportOperation::create,allocator);}
c::Properties* __fastcall privateWriter(c::Properties* out,void*,const void* map){++privateHits;return c::write_native_transport(out,map,c::PacketSpace::private_data,c::TransportOperation::create,{},allocator);}
unsigned sdkMode=0,sdkCalls=0,submissionType=3;void* sdkToken;
int __cdecl unlocked(void*){return 0;}
long __stdcall sdkCreate(void*,void*,void* dto,void*,void* token,void** handle){
 ++sdkCalls;sdkToken=token;
 for(auto space:{c::PacketSpace::search_data,c::PacketSpace::private_data}){
  unsigned offset=space==c::PacketSpace::search_data?0xcu:0x18u;
  unsigned count=at<unsigned>(dto,offset);auto keys=at<char**>(dto,offset+4),values=at<char**>(dto,offset+8);
  check(count>0&&count<=30,"Create property count");std::vector<c::TextField> fields;
  for(unsigned n=0;n<count;++n){check(values[n],"Create must not contain deletion markers");fields.emplace_back(keys[n],values[n]);}
  if(submissionType!=3){
   check(c::select_protocol(fields,space,true)==c::Protocol::legacy,"chat Create stays legacy");std::string joined;for(const auto& f:fields)joined+=f.second;
   check(joined.find(space==c::PacketSpace::search_data?"mod_name:plain;":"desc:plain;")!=std::string::npos,"chat payload reaches SDK");continue;
  }
  auto decoded=c::decode_transport(fields,space);bool found=false;
  for(const auto& [key,value]:decoded.fields)if(key==(space==c::PacketSpace::search_data?"mod_name":"desc"))found=value=="value;EOP";
  check(found,"both Create payloads reach SDK boundary");
 }
 if(sdkMode==3)throw std::bad_alloc();
 if(sdkMode==0){*handle=reinterpret_cast<void*>(0x1234);return 0;}
 return static_cast<long>(0x80070057UL);
}
void patchPointer(void* address,void* value){DWORD old,tmp;check(VirtualProtect(address,4,PAGE_READWRITE,&old)!=0,"protect IAT");memcpy(address,&value,4);check(VirtualProtect(address,4,old,&tmp)!=0,"restore IAT protection");}
// Native Create: six scalar arguments,40-byte function,then type; callee pops68.
__declspec(naked)void invoke(void*,void*){__asm{
 push ebp
 mov ebp,esp
 push esi
 push edi
 sub esp,44h
 mov edi,esp
 mov esi,[ebp+12]
 mov ecx,6
 rep movsd
 mov dword ptr[esp+3ch],0
 mov eax,[ebp+12]
 mov edx,[eax+40h]
 mov [esp+40h],edx
 mov ecx,[eax+3ch]
 test ecx,ecx
 jz empty
 mov eax,[ecx]
 lea edx,[esp+18h]
 push edx
 call dword ptr[eax]
 mov [esp+3ch],eax
empty:
 mov ecx,[ebp+8]
 call dword ptr[createAddress]
 pop edi
 pop esi
 pop ebp
 ret
}}
int main(int argc,char** argv){try{
 SetUnhandledExceptionFilter(crash);
 check(argc==2,"path");SetErrorMode(SEM_FAILCRITICALERRORS|SEM_NOGPFAULTERRORBOX);
 auto path=std::filesystem::canonical(argv[1]);auto id=rf::inspect_binary(path);
 check(id.machine==IMAGE_FILE_MACHINE_I386&&id.sha256=="ec7a6c18f03c6d7463fc3d36b7f663ec23c1477225d46b202b29756ef7554abc"&&id.guid=="d36f6bf3-9aa0-4388-895e-f3e8f776e191"&&id.age==1,"identity");
 auto b=reinterpret_cast<byte*>(LoadLibraryExW(path.c_str(),nullptr,LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR|LOAD_LIBRARY_SEARCH_DEFAULT_DIRS));check(b,"load");imageBase=reinterpret_cast<std::uintptr_t>(b);createAddress=b+0x31f20;
 allocateOriginal=reinterpret_cast<void*(__cdecl*)(size_t)>(b+0x868f6);allocator={allocate,release};
 rf::HookManager hooks(b,id.image_size);
 std::vector<rf::HookRequest> requests{{"array_free",0x86811,{b+0x86811,b+0x86816},rf::HookKind::inline_hook,reinterpret_cast<void*>(&release),&freeOriginal}};
 // Actual caller bridges; original writer constructors remain untouched.
 auto senders=c::sender_hooks_at(reinterpret_cast<std::uintptr_t>(b));requests.insert(requests.end(),senders.begin(),senders.end());
 requests.push_back({"array_allocate",0x868f6,{b+0x868f6,b+0x868ff},rf::HookKind::inline_hook,reinterpret_cast<void*>(&allocate),reinterpret_cast<void**>(&allocateOriginal)});
 requests.push_back({"registration_boundary",0x327c0,{b+0x327c0,b+0x327c5},rf::HookKind::mid_hook,reinterpret_cast<void*>(&registering)});
 allocateOriginal=nullptr; // HookManager publishes the trampoline into an empty receiver.
 hooks.install("fixture",requests);
 unsigned cases=0;
 for(bool recovered:{false,true}){
 rf::HookManager recovery(b,id.image_size);
 if(recovered)recovery.install("create_recovery",c::create_entry_hooks_at(reinterpret_cast<std::uintptr_t>(b)));
 for(unsigned storage=0;storage<3;++storage)for(unsigned bad=0;bad<12;++bad){
  if(bad>=4&&(!recovered||!storage))continue;
  if(bad>=7&&bad<=9)continue; // Writer-triggered nesting belongs to the constructor fixture.
  failCopy=bad==5;throwNotify=bad==4||bad==6;nestedMode=bad>=7&&bad<=9?bad-6:0;insideNested=false;
  alignas(8) byte proxy[0x500]{},member[72]{},args[68]{};
  auto lobby=proxy+0xa0;reinterpret_cast<void*(__thiscall*)(void*)>(b+0xb830)(lobby);
  if(bad>=9){reinterpret_cast<void*(__thiscall*)(void*)>(b+0xb830)(proxy+0x20c);at<char>(proxy,0x328)='x';at<unsigned>(proxy,0x338)=1;}
  if(bad==4){at<char>(proxy,0x1bc)='x';at<unsigned>(proxy,0x1cc)=1;}
  for(unsigned off:{0u,24u,48u})at<unsigned>(member,off+20)=15;
  const char* entity[]{"","title_player_account"};std::string region;
  std::unordered_map<std::wstring,std::wstring> input{{L"name",L"Lobby"},{L"mod_name",L"plain"}};
  auto key=(bad<2||bad>=4)?L"mod_name":L"desc";input[key]=(bad<4&&bad%2)?std::wstring(5000,L'x'):std::wstring(1,wchar_t(0xd800));const auto before=input;
  at<void*>(args,0)=entity;at<unsigned>(args,4)=8;at<unsigned>(args,8)=0;at<void*>(args,12)=&input;at<void*>(args,16)=member;at<void*>(args,20)=&region;at<unsigned>(args,64)=bad>=10?bad-9:3;
  void* vt[5]{};vt[0]=reinterpret_cast<void*>(&copy);vt[1]=vt[0];vt[2]=reinterpret_cast<void*>(&notify);vt[4]=reinterpret_cast<void*>(&destroy);
  Payload source{vt,storage==2};at<void*>(args,60)=storage?&source:nullptr;
  live=copies=destroys=notifications=publicHits=privateHits=registrations=0;unsigned caught=0;
  nestedSelf=proxy;nestedArguments=args;
  try{invoke(proxy,args);}catch(const std::range_error&){caught=1;}catch(const std::length_error&){caught=2;}
  check(caught==(bad==4||bad==6?1u:recovered&&storage?0u:bad%2?2u:1u),"writer exception/recipient propagation");
  check(notifications==(bad>=7&&bad<=9?2u:unsigned(recovered&&storage))&&!live&&copies==(bad>=10?1u:bad==9?3u:bad==7||bad==8?4u:unsigned(storage?recovered&&bad!=5?2:1:0))&&destroys==copies,"callback completion/ownership");
  if(recovered&&storage)check(static_cast<unsigned long>(notifiedResult)==(bad==4||bad>=10?0x892356c9UL:bad==5?0x8007000eUL:0x80070057UL),"correct error mapping");
  check(!registrations,"Create did not reach callback registration or subsequent SDK call");
  check(arrays.empty()&&input==before,"transport allocation cleanup/input preservation");
  if(bad>=9)reinterpret_cast<void(__thiscall*)(void*)>(b+0xbb20)(proxy+0x20c);
  reinterpret_cast<void(__thiscall*)(void*)>(b+0xbb20)(lobby);++cases;
 }
 if(recovered){
  recovery.install("rejected_create",rf::multiplayer_callback_lifetime::rejected_create_hooks_at(reinterpret_cast<std::uintptr_t>(b)));
  auto oldSdk=at<void*>(b,0x981c4),oldLock=at<void*>(b,0x98058),oldUnlock=at<void*>(b,0x98054);
  patchPointer(b+0x981c4,reinterpret_cast<void*>(&sdkCreate));patchPointer(b+0x98058,reinterpret_cast<void*>(&unlocked));patchPointer(b+0x98054,reinterpret_cast<void*>(&unlocked));
  for(unsigned storage:{1u,2u})for(unsigned type:{3u,1u,2u})for(sdkMode=0;sdkMode<4;++sdkMode){
   std::cerr<<"submission storage="<<storage<<" mode="<<sdkMode<<"\n";
   submissionType=type;nestedMode=0;insideNested=failCopy=false;throwNotify=sdkMode==2;
   alignas(8) byte proxy[0x500]{},member[72]{},args[68]{},head[12]{};
   auto lobby=proxy+(type==3?0xa0:0x20c);auto dispatcher=proxy+0x30;
   reinterpret_cast<void*(__thiscall*)(void*)>(b+0xb830)(lobby);
   at<void*>(dispatcher,0x30)=head;at<void*>(head,0)=head;at<void*>(head,4)=head;
   for(unsigned off:{0u,24u,48u})at<unsigned>(member,off+20)=15;
   const char* entity[]{"","title_player_account"};std::string region;
   std::unordered_map<std::wstring,std::wstring> input{{L"name",L"Lobby"},{L"mod_name",L"value;EOP"},{L"desc",L"value;EOP"}};if(type!=3){input[L"mod_name"]=L"plain";input[L"desc"]=L"plain";}const auto before=input;
   at<void*>(args,0)=entity;at<unsigned>(args,4)=8;at<void*>(args,12)=&input;at<void*>(args,16)=member;at<void*>(args,20)=&region;at<unsigned>(args,64)=type;
   void* vt[5]{};vt[0]=reinterpret_cast<void*>(&copy);vt[1]=vt[0];vt[2]=reinterpret_cast<void*>(&notify);vt[4]=reinterpret_cast<void*>(&destroy);
   Payload source{vt,storage==2};at<void*>(args,60)=&source;
   live=copies=destroys=notifications=publicHits=privateHits=registrations=sdkCalls=0;sdkToken=nullptr;unsigned caught=0;
   try{invoke(proxy,args);}catch(const std::range_error&){caught=1;}catch(const std::bad_alloc&){caught=2;}
   check(caught==(sdkMode==2?1u:sdkMode==3?2u:0u),"post-registration exception must not be recovered");
   check(sdkCalls==1&&registrations==1,"Create submission routing");
   check(notifications==unsigned(sdkMode==1||sdkMode==2),"no duplicate/post-submission synthetic completion");
   if(sdkMode==1||sdkMode==2)check(static_cast<unsigned long>(notifiedResult)==0x80070057UL,"original SDK rejection forwarded");
   const bool retained=sdkMode==0||sdkMode==3;check(at<unsigned>(dispatcher,0x34)==unsigned(retained),"registration ownership");
   // This audited pop/variant-destroy primitive is generic; fixture teardown owns the retained token.
   if(retained)check(c::cancel_native_update_registration(reinterpret_cast<std::uintptr_t>(b),dispatcher,sdkToken),"fixture releases pending Create token");
   check(!live&&copies==destroys&&arrays.empty()&&input==before,"Create submission ownership/cleanup");
   reinterpret_cast<void(__thiscall*)(void*)>(b+0xbb20)(lobby);++cases;
  }
  patchPointer(b+0x981c4,oldSdk);patchPointer(b+0x98058,oldLock);patchPointer(b+0x98054,oldUnlock);
 }
 }
 std::cout<<"PASS "<<cases<<" full original Create through actual sender call-site bridges: expected callback completion, all tracked transport arrays released, controlled SDK boundary, no network/game.\n";return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
