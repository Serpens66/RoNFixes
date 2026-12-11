#include <windows.h>
#include <array>
#include <vector>
#include <cstring>
#include <iostream>
#include <stdexcept>
#include "statechange_fixture.hpp"
struct Node {Node* prev;Node* next;};
void require(bool ok){if(!ok)throw std::runtime_error("native statechange list order");}
// Native fragments use a caller-owned frame; preserve the real caller frame.
__declspec(naked) void run_member(void*,void*,void*,void*) {__asm {
 push ebp
 push esi
 push edi
 push ebx
 mov eax,[esp+20]
 mov edx,[esp+24]
 mov edi,[esp+28]
 mov ebx,[esp+32]
 mov ebp,edx
 call eax
 pop ebx
 pop edi
 pop esi
 pop ebp
 ret
}}
__declspec(naked) void run_capacity(void*,void*,void*,void*) {__asm {
 push ebp
 push esi
 push edi
 push ebx
 mov eax,[esp+20]
 mov edx,[esp+24]
 mov ebx,[esp+28]
 mov edi,[esp+32]
 mov ebp,edx
 call eax
 pop ebx
 pop edi
 pop esi
 pop ebp
 ret
}}
void make(Node* head,const std::vector<Node*>& nodes){head->next=head->prev=head;for(auto node:nodes){node->prev=head->prev;node->next=head;head->prev->next=node;head->prev=node;}}
void check(Node* head,const std::vector<Node*>& expected){auto node=head->next;auto prev=head;for(auto want:expected){require(node==want&&node->prev==prev);prev=node;node=node->next;}require(node==head&&head->prev==prev);}
int main(){try{
 auto code=static_cast<unsigned char*>(VirtualAlloc(nullptr,4096,MEM_COMMIT|MEM_RESERVE,PAGE_EXECUTE_READWRITE));require(code!=nullptr);
 memcpy(code,member_split,sizeof(member_split));memcpy(code+256,capacity_split,sizeof(capacity_split));FlushInstructionCache(GetCurrentProcess(),code,4096);
 unsigned cases=0;
 for(unsigned n=1;n<=16;++n)for(unsigned cut=0;cut<n;++cut)for(unsigned mode=0;mode<2;++mode)for(unsigned pending=0;pending<(mode?5u:1u);++pending){
  std::array<unsigned,32> frame{};alignas(4) unsigned char service[96]{};std::array<Node,21> nodes{};
  auto fp=frame.data()+16;auto current=reinterpret_cast<Node*>(reinterpret_cast<unsigned char*>(fp)-32);auto queued=reinterpret_cast<Node*>(service+0x38);
  std::vector<Node*> input,older_queue;for(unsigned i=0;i<n;++i)input.push_back(&nodes[i]);for(unsigned i=0;i<pending;++i)older_queue.push_back(&nodes[n+i]);
  make(current,input);make(queued,older_queue);
  if(mode)run_capacity(code+256,fp,service,input[cut]);else run_member(code,fp,service,input[cut]);
  std::vector<Node*> prefix(input.begin(),input.begin()+cut),suffix(input.begin()+cut,input.end());suffix.insert(suffix.end(),older_queue.begin(),older_queue.end());
  check(current,prefix);check(queued,suffix);++cases;
 }
 VirtualFree(code,0,MEM_RELEASE);
 std::cout<<"PASS "<<cases<<" original x86 splice cases: retained prefix and deferred suffix preserve order; capacity fallback prepends the remaining prefix ahead of previously deferred events. Only list fragments executed; selection, callbacks, SDK threads and allocation failure trigger are outside this fixture.\n";
 return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
