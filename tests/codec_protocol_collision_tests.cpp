#include <windows.h>
#include "game/ee2024/build.hpp"
#include "fixes/multiplayer_text_codec/property_buffer.hpp"
#include "fixes/multiplayer_text_codec/payload.hpp"
#include "fixes/multiplayer_text_codec/protocol.hpp"
#include <unordered_map>
#include <iostream>
namespace codec=rf::multiplayer_text_codec;
void check(bool b,const char* why){if(!b)throw std::runtime_error(why);}
int main(int argc,char** argv){try{
 check(argc==2,"DLL path");SetErrorMode(SEM_FAILCRITICALERRORS|SEM_NOGPFAULTERRORBOX);
 const auto path=std::filesystem::canonical(argv[1]);const auto i=rf::inspect_binary(path);
 check(i.machine==IMAGE_FILE_MACHINE_I386&&i.sha256=="ec7a6c18f03c6d7463fc3d36b7f663ec23c1477225d46b202b29756ef7554abc"&&i.guid=="d36f6bf3-9aa0-4388-895e-f3e8f776e191"&&i.age==1,"Proxy identity");
 auto b=reinterpret_cast<unsigned char*>(LoadLibraryExW(path.c_str(),nullptr,LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR|LOAD_LIBRARY_SEARCH_DEFAULT_DIRS));check(b,"load");
 using Map=std::unordered_map<std::wstring,std::wstring>;
 auto privateWriter=reinterpret_cast<void*(__thiscall*)(codec::Properties*,const Map*)>(b+0x2f780);
 auto publicWriter=reinterpret_cast<void*(__thiscall*)(codec::Properties*,const Map*,int,int,int,int,const std::wstring*,const std::wstring*,const std::string*,const std::wstring*,int)>(b+0x2e430);
 auto destroy=reinterpret_cast<void(__thiscall*)(codec::Properties*)>(b+0x2ff90);
 const codec::TextField target[]{ {"a",";"} };const auto encoded=codec::encode_payload(target);
 check(encoded=="RoNFixes/1;1:1:1:a;","candidate witness");
 // Native DTO filtering uses ECX, despite the decompiler's cdecl label.
 // Metadata is not automatically hidden merely because it uses a service key.
 auto isReserved=reinterpret_cast<bool(__thiscall*)(const std::string*)>(b+0x2e210);
 for(const auto& key: {std::string("number_key1"),std::string("string_key10")})
  check(isReserved(&key),"native reserved-key positive control");
 for(const auto& key: {std::string(codec::search_protocol_key),std::string(codec::private_protocol_key),std::string("string_key11")})
  check(!isReserved(&key),"protocol markers are not native DTO-reserved properties");
 std::cout<<"PASS original DTO property classifier: both protocol markers remain visible without explicit filtering.\n";
 unsigned cases=0;
 for(bool search:{false,true}){
  Map input{{L"RoNFixes/1;1",L"1:1:a"}};if(search)input.emplace(L"name",L"Lobby");const auto before=input;
  codec::Properties output{};std::wstring text=L"test";std::string owner="owner";
  if(search)publicWriter(&output,&input,0,0,8,3,&text,&text,&owner,&text,8);else privateWriter(&output,&input);
  std::vector<codec::TextField> properties;
  for(unsigned n=0;n<output.count;++n)properties.emplace_back(output.keys[n],output.values[n]);
  auto space=search?codec::PacketSpace::search_data:codec::PacketSpace::private_data;
  check(codec::select_protocol(properties,space,true)==codec::Protocol::legacy,"ambiguous native payload remains legacy");
  properties.emplace_back(codec::protocol_key(space),codec::protocol_version);
  check(codec::select_protocol(properties,space,true)==codec::Protocol::version1,"explicit marker selects new format");
  check(codec::select_protocol(properties,space,false)==codec::Protocol::legacy,"chat remains native");
  properties.back().second="RoNFixes/999";
  check(codec::select_protocol(properties,space,true)==codec::Protocol::unsupported,"unknown version not legacy");
  properties.emplace_back(codec::protocol_key(space),codec::protocol_version);
  check(codec::select_protocol(properties,space,true)==codec::Protocol::malformed,"duplicate marker refused");
  bool found=false;
  for(unsigned n=0;n<output.count;++n)if(std::string_view(output.keys[n])==(search?"string_key11":"1")){
   std::cout<<"wire search="<<search<<" value=["<<output.values[n]<<"] expected=["<<encoded<<"]\n";
   check(output.values[n]==encoded,"original writer emits candidate payload verbatim");
   auto decoded=codec::decode_payload(output.values[n]);check(decoded.size()==1&&decoded[0]==target[0],"strict candidate decoder accepts distinct legacy fields");found=true;
  }
  check(found&&input==before,"witness present and input unchanged");destroy(&output);++cases;
 }
 for(auto space:{codec::PacketSpace::private_data,codec::PacketSpace::search_data}){
  for(auto value:{std::string_view{},std::string_view("RoNFixes/1\0",11)}){
   const codec::TextField malformed[]{{codec::protocol_key(space),value}};
   check(codec::select_protocol(malformed,space,true)==codec::Protocol::malformed,"empty/NUL marker refused");
  }
  std::vector<codec::TextField> excess(31,{"unrelated","x"});excess.back()={codec::protocol_key(space),codec::protocol_version};
  check(codec::select_protocol(excess,space,true)==codec::Protocol::malformed,"marked oversized property bag refused");
  check(codec::select_protocol(excess,space,false)==codec::Protocol::legacy,"chat bypasses new validation");
 }
 std::cout<<"PASS explicit protocol selection for native ambiguity witnesses, game/chat, missing/known/unknown/duplicate/empty/NUL markers and over-capacity bags.\n";
 unsigned capacityCases=0;
 for(bool search:{false,true})for(bool totalOnly:{false,true}){
  Map input;if(search)input.emplace(L"name",L"Lobby");
  if(totalOnly){for(unsigned k=0;k<(search?6u:22u);++k)input.emplace(L"key"+std::to_wstring(k),std::wstring(200,L'x'));}
  else input.emplace(L"key",std::wstring(search?257:1001,L'x'));
  codec::Properties output{};std::wstring text=L"test";std::string owner="owner";
  if(search)publicWriter(&output,&input,0,0,8,3,&text,&text,&owner,&text,8);else privateWriter(&output,&input);
  size_t bytes=0,largest=0;for(unsigned k=0;k<output.count;++k){auto length=strlen(output.values[k]);bytes+=length;largest=std::max(largest,length);}
  check(output.count<=30,"bounded witness arrays");
  if(totalOnly)check(bytes>(search?1024u:4096u)&&largest<=(search?256u:1000u),"aggregate limit witness");
  else check(largest>(search?256u:1000u),"single-value limit witness");
  std::cout<<"capacity search="<<search<<" totalOnly="<<totalOnly<<" count="<<output.count<<" max="<<largest<<" total="<<bytes<<"\n";
  destroy(&output);++capacityCases;
 }
 std::cout<<"PASS "<<capacityCases<<" original serializer capacity witnesses against documented current service limits; ASCII only, no request sent.\n";
 std::cout<<"PASS "<<cases<<" original private/public writer ambiguity witnesses: legacy (RoNFixes/1;1,1:1:a) and versioned (a,;) have identical payload bytes. No game or SDK calls.\n";return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
