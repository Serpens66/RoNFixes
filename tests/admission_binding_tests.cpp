#include "fixes/multiplayer_lobby_admission/binding.hpp"
#include <iostream>
#include <vector>
using namespace rf::multiplayer_lobby_admission;
namespace ca=rf::multiplayer_creation_attempt;
void check(bool ok){if(!ok)throw std::runtime_error("admission bootstrap binding");}
std::int32_t __stdcall leave(std::uintptr_t,const ca::EntityKey*,void*){throw std::runtime_error("unexpected SDK call");}
void __fastcall clear(void*,void*,unsigned){throw std::runtime_error("unexpected clear call");}
int main(){try{
    std::vector<unsigned char> image(0xc4000);
    auto base=reinterpret_cast<std::uintptr_t>(image.data());
    (void)ca::callback_hooks_at(base);
    auto clearing=reinterpret_cast<ca::ClearLobby>(clear);
    {Binding invalid;bool refused=false;try{invalid.prepare(base,nullptr,clearing);}catch(const std::invalid_argument&){refused=true;}check(refused&&invalid.hooks().empty());}
    for(auto state:{-1,1,7}){
        *reinterpret_cast<int*>(base+0xc3a84)=state;
        Binding late;bool refused=false;try{late.prepare(base,leave,clearing);}catch(const std::logic_error&){refused=true;}check(refused&&late.hooks().empty());
    }
    *reinterpret_cast<int*>(base+0xc3a84)=0;
    for(unsigned retry=0;retry<3;++retry){
        Binding first;first.prepare(base,leave,clearing);check(first.hooks().size()==8);
        Binding duplicate;bool refused=false;try{duplicate.prepare(base,leave,clearing);}catch(const std::logic_error&){refused=true;}check(refused&&duplicate.hooks().empty());
        // A rejected duplicate's destructor must not disconnect the first binding.
        bool sameRefused=false;try{first.prepare(base,leave,clearing);}catch(const std::logic_error&){sameRefused=true;}check(sameRefused);
    }
    std::cout<<"PASS bootstrap binding: missing API and constructing/constructed service refused, duplicate ownership refused, three prepare/rollback cycles; synthetic memory, no SDK calls.\n";
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
