#include "fixes/multiplayer_creation_attempt/client_pin.hpp"
#include <windows.h>
#include <iostream>
#include <vector>
#include <memory>
#include <thread>
#include <stdexcept>
#include <limits>
#include "client_pin_fixture.hpp"
using namespace rf::multiplayer_creation_attempt;
unsigned deleted;bool bad;std::uintptr_t table;
void __cdecl delete_block(void* block,unsigned size) {if(size!=16)bad=true;++deleted;HeapFree(GetProcessHeap(),0,block);}
std::uintptr_t* block(std::uintptr_t object) {
 auto p=static_cast<std::uintptr_t*>(HeapAlloc(GetProcessHeap(),HEAP_ZERO_MEMORY,16));if(!p)throw std::bad_alloc();
 p[0]=table;p[1]=1;p[2]=1;p[3]=object;return p;
}
void require(bool value) {if(!value)throw std::runtime_error("ClientPin lifetime contract");}
int main() {
 auto base=static_cast<unsigned char*>(VirtualAlloc(nullptr,0x100000,MEM_RESERVE|MEM_COMMIT,PAGE_EXECUTE_READWRITE));if(!base)return 2;
 for(auto& s:pin_segments)memcpy(base+s.rva,s.bytes.data(),s.bytes.size());
 for(auto r:pin_relocations)*reinterpret_cast<unsigned*>(base+r)+=unsigned(reinterpret_cast<std::uintptr_t>(base)-0x10000000);
 base[0x864c6]=0xe9;auto relative=std::uint32_t(reinterpret_cast<std::uintptr_t>(delete_block)-reinterpret_cast<std::uintptr_t>(base+0x864cb));memcpy(base+0x864c7,&relative,4);
 FlushInstructionCache(GetCurrentProcess(),base,0x100000);table=reinterpret_cast<std::uintptr_t>(base+0x9c0fc);
 try {
  auto owner=GetCurrentThreadId();
  {auto b=block(0x1234);std::uintptr_t slot[]={0x1234,reinterpret_cast<std::uintptr_t>(b)};
   {ClientPin pin(owner,table);require(pin.bind(slot)&&pin.matches(slot)&&b[1]==1&&b[2]==2);require(pin.bind(slot)&&b[2]==2);}
   require(b[1]==1&&b[2]==1&&!deleted);HeapFree(GetProcessHeap(),0,b);
  }
  {auto b=block(0x1234);std::uintptr_t slot[]={0x1234,reinterpret_cast<std::uintptr_t>(b)};
   {ClientPin pin(owner,table);require(pin.bind(slot));
    // Simulate native last-strong release: object lifetime ends; implicit weak disappears.
    b[1]=0;--b[2];require(!pin.matches(slot)&&b[2]==1&&!deleted);
   }require(deleted==1);
  }
  {auto b=block(0x1234),other=block(0x1234);std::uintptr_t slot[]={0x1234,reinterpret_cast<std::uintptr_t>(b)};
   {ClientPin pin(owner,table);require(pin.bind(slot));slot[1]=reinterpret_cast<std::uintptr_t>(other);require(!pin.matches(slot)&&!pin.bind(slot));
    slot[1]=reinterpret_cast<std::uintptr_t>(b);slot[0]=0x5678;require(!pin.matches(slot));}
   require(b[2]==1&&other[2]==1);HeapFree(GetProcessHeap(),0,b);HeapFree(GetProcessHeap(),0,other);
  }
  {auto b=block(0x1234);std::uintptr_t slot[]={0x1234,reinterpret_cast<std::uintptr_t>(b)};
   ClientPin pin(owner,table);b[0]=0;require(!pin.bind(slot));b[0]=table;b[3]=0x5678;require(!pin.bind(slot));b[3]=slot[0];
   b[1]=0;require(!pin.bind(slot));b[1]=1;b[2]=std::numeric_limits<long>::max();require(!pin.bind(slot));b[2]=1;
   bool rejected=false;std::thread t([&]{rejected=!pin.bind(slot)&&!pin.matches(slot);});t.join();require(rejected&&b[2]==1);
   require(!pin.bind(nullptr));HeapFree(GetProcessHeap(),0,b);
  }
  {auto b=block(0x1234);std::uintptr_t slot[]={0x1234,reinterpret_cast<std::uintptr_t>(b)};
   auto one=std::make_unique<ClientPin>(owner,table);auto two=std::make_unique<ClientPin>(owner,table);
   require(one->bind(slot)&&two->bind(slot)&&b[1]==1&&b[2]==3);one.reset();require(b[2]==2);
   b[1]=0;--b[2];require(deleted==1);two.reset();require(deleted==2);
  }
  require(!bad);VirtualFree(base,0,MEM_RELEASE);
  std::cout<<"PASS 5 ClientPin scenarios: no strong retention, native final weak deletion, slot identity, ABI/thread rejection, multiple pins. Strong destruction simulated; native Delete_this bodies executed.\n";
  return 0;
 }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
