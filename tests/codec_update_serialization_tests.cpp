#include <windows.h>
#include "game/ee2024/build.hpp"
#include "fixes/multiplayer_text_codec/transport_update.hpp"
#include <iostream>
namespace c=rf::multiplayer_text_codec;
void check(bool ok,const char* msg){if(!ok)throw std::runtime_error(msg);}
int main(int argc,char**argv){try{
 check(argc==2,"SDK path");SetErrorMode(SEM_FAILCRITICALERRORS|SEM_NOGPFAULTERRORBOX);
 auto path=std::filesystem::canonical(argv[1]);auto i=rf::inspect_binary(path);
 check(i.machine==IMAGE_FILE_MACHINE_I386&&i.sha256=="3a6e7a0fadce8c9ddb5da8a571de4c58fb9f040faf6a5f68c9962d93e4c4fad8"&&i.guid=="adb1a626-007f-4f2f-9970-b98f736401d8"&&i.age==1,"SDK identity");
 auto b=reinterpret_cast<unsigned char*>(LoadLibraryExW(path.c_str(),nullptr,LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR|LOAD_LIBRARY_SEARCH_DEFAULT_DIRS));check(b,"load");
 auto size=reinterpret_cast<unsigned(__cdecl*)(unsigned,const char*const*)>(b+0x41fb0);
 auto serialize=reinterpret_cast<long(__cdecl*)(unsigned,const char*const*,unsigned,void*,std::uintptr_t*)>(b+0x2a2b0);
 unsigned cases=0;
 for(auto space:{c::PacketSpace::private_data,c::PacketSpace::search_data}){
  c::OwnedFields reserved;if(space==c::PacketSpace::search_data)for(auto key:c::reserved_search_keys)reserved.emplace_back(key,"0");
  for(unsigned n:{0u,500u,space==c::PacketSpace::search_data?900u:4000u}){
   std::string value(n,'x');const c::TextField fields[]{{"a",value}};
   auto update=c::encode_transport_update(fields,space,c::field_views(reserved));
   std::vector<const char*> keys,values;
   for(const auto& f:update){keys.push_back(f.first.c_str());values.push_back(f.second?f.second->c_str():nullptr);}
   for(const auto* array:{&keys,&values}){
    auto bytes=size(static_cast<unsigned>(array->size()),array->data());
    std::vector<unsigned> storage(bytes/4+2,0x12345678);auto dest=storage.data()+1;std::uintptr_t remaining[2]{};
    check(serialize(static_cast<unsigned>(array->size()),array->data(),bytes,dest,remaining)==0,"serialize result");
    check(storage.front()==0x12345678&&storage.back()==0x12345678&&remaining[0]==0&&remaining[1]==reinterpret_cast<std::uintptr_t>(dest)+bytes,"span bounds");
    auto copied=reinterpret_cast<const char*const*>(dest);
    for(unsigned index=0;index<array->size();++index){
     if(!(*array)[index])check(!copied[index],"null deletion preserved");
     else check(copied[index]&&std::string_view(copied[index])==(*array)[index],"owned string preserved");
    }
   }
   ++cases;
  }
 }
 std::cout<<"PASS "<<cases<<" marked update plans through original SDK SerializedSize/Serialize for keys and nullable values; null deletions, strings and guarded output bounds preserved. No request or game.\n";return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
