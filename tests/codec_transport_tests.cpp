#include "fixes/multiplayer_text_codec/transport_update.hpp"
#include <map>
#include <iostream>
#include <algorithm>
namespace c=rf::multiplayer_text_codec;
void check(bool ok){if(!ok)throw std::runtime_error("transport assertion");}
template<class F>void refused(F f){bool caught=false;try{f();}catch(const std::exception&){caught=true;}check(caught);}
int main(){try{
 unsigned cases=0;
 for(auto space:{c::PacketSpace::private_data,c::PacketSpace::search_data}){
  c::OwnedFields reserved;
  if(space==c::PacketSpace::search_data)for(auto key:c::reserved_search_keys)reserved.emplace_back(key,key.starts_with("number")?"0":"test");
  const auto reservedViews=c::field_views(reserved);
  for(unsigned n:{0u,1u,240u,250u,253u,254u,255u,256u,257u,500u,700u}){
   std::string value(n,'x');value+=";:EOP\xf0\x9f\x98\x80";
   c::OwnedFields original{{"a;:",value},{"empty",""}};
   auto wire=c::encode_transport(c::field_views(original),space,reservedViews);
   auto views=c::field_views(wire);std::reverse(views.begin(),views.end());
   auto result=c::decode_transport(views,space);check(result.fields==original);check(result.reserved.size()==reserved.size());
   std::size_t total=0;for(const auto& f:wire){total+=f.second.size();check(c::utf8_to_utf16(f.second).size()<=c::value_limit(space));}
   check(total<=c::total_limit(space)&&wire.size()<=30);++cases;
  }
  // Find the exact ASCII aggregate boundary with the actual marker/reserved overhead.
  unsigned last=0;for(unsigned n=0;n<=c::total_limit(space);++n){
   std::string value(n,'x');const c::TextField f[]{{"a",value}};
   try{auto wire=c::encode_transport(f,space,reservedViews);last=n;}
   catch(const std::length_error&){check(n==last+1);break;}
  }
  std::string value(last,'x');const c::TextField f[]{{"a",value}};
  auto wire=c::encode_transport(f,space,reservedViews);check(c::decode_transport(c::field_views(wire),space).fields[0].second==value);
  std::string tooLong(last+1,'x');const c::TextField over[]{{"a",tooLong}};refused([&]{c::encode_transport(over,space,reservedViews);});
  auto bad=wire;bad.pop_back();refused([&]{c::decode_transport(c::field_views(bad),space);});
  bad=wire;bad.push_back(wire.front());refused([&]{c::decode_transport(c::field_views(bad),space);});
  bad=wire;for(auto& p:bad)if(p.first==c::packet_key(space,c::first_packet_index(space))){p.second="EOP";break;}refused([&]{c::decode_transport(c::field_views(bad),space);});
  bad=wire;for(auto& p:bad)if(p.first==c::protocol_key(space))p.second="future";refused([&]{c::decode_transport(c::field_views(bad),space);});
  const c::TextField invalid[]{{"a",std::string_view("\xed\xa0\xbd",3)}};refused([&]{c::encode_transport(invalid,space,reservedViews);});
  const c::TextField nul[]{{"a",std::string_view("x\0y",3)}};refused([&]{c::encode_transport(nul,space,reservedViews);});
  // Simulate an unseen earlier large update followed by shorter and larger replacements.
  std::map<std::string,std::string> server;
  for(unsigned n:{last,0u,500u,1u,last,0u}){
   std::string current(n,'x');const c::TextField fields[]{{"a",current}};
   auto update=c::encode_transport_update(fields,space,reservedViews);check(update.size()==30);
   for(const auto& [key,changed]:update){if(changed)server[key]=*changed;else server.erase(key);}
   c::OwnedFields snapshot(server.begin(),server.end());auto views=c::field_views(snapshot);
   c::validate_transport_bag(views,space);check(c::decode_transport(views,space).fields[0].second==current);
   auto expected=c::encode_transport(fields,space,reservedViews);
   check(server==std::map<std::string,std::string>(expected.begin(),expected.end()));
  }
  if(space==c::PacketSpace::search_data)refused([&]{c::encode_transport({},space,{});});
  auto empty=c::encode_transport({},space,reservedViews);check(c::decode_transport(c::field_views(empty),space).fields.empty());
  std::cout<<"aggregate boundary space="<<unsigned(space)<<" raw value="<<last<<" bytes\n";
 }
 std::cout<<"PASS "<<cases<<" delimiter/Unicode round trips, empty fields, shuffled wire order, exact aggregate boundaries, overflow and malformed packet rejection. Full-namespace update deletions clear stale packets across grow/shrink sequences. Pure transport; no native game/SDK.\n";return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
