#include "module.hpp"
#include "fixes/multiplayer_search_failure/module.hpp"
#include <cstring>
#include <functional>
#include <new>
#include <stdexcept>
namespace rf::multiplayer_search_recovery {
namespace {
std::uintptr_t base{};
void* original_completion{};
using Completion=void(__thiscall*)(void*,void**,long*);
using Update=void(__thiscall*)(void*,const void*,unsigned,bool);
using Tidy=void(__thiscall*)(void*);
struct NativeString { unsigned words[6]; };
void status_call(void* receiver,long status) {
    if(!receiver) {
        // Preserve the original module's bad_function_call exception ABI.
        reinterpret_cast<void(__cdecl*)()>(*reinterpret_cast<void**>(base+0x98074))();
        return;
    }
    const auto table=*reinterpret_cast<void***>(receiver);
    reinterpret_cast<void(__thiscall*)(void*,long*)>(table[2])(receiver,&status);
}
bool report_failure(void* receiver,long status) {
    if(!receiver)return false;
    const auto table=*reinterpret_cast<std::uintptr_t*>(receiver);
    if(table==base+0x9b2a0||table==base+0x9b3f0) {status_call(receiver,status);return true;}
    if(table!=base+0x9b55c)return false;
    // A generic failed chat search creates a room. Notify its error callback directly instead.
    const wchar_t* message=status==static_cast<long>(0x8007000eu)?L"Not enough memory to read lobby data.":L"Invalid lobby data.";
    NativeString text{};
    reinterpret_cast<void*(__thiscall*)(void*,const wchar_t*,unsigned)>(base+0x8980)
        (&text,message,static_cast<unsigned>(std::char_traits<wchar_t>::length(message)));
    // Native20d70 owns the by-value string on both return and C++ exception paths.
    reinterpret_cast<void(__thiscall*)(void*,NativeString)>(base+0x20d70)
        (static_cast<unsigned char*>(receiver)+0x38,text);
    return true;
}
void update_transaction(void* manager,const void* results,unsigned count,bool chat) {
    auto selected=static_cast<unsigned char*>(manager)+(chat?12:0);
    alignas(4) unsigned char previous[12];
    std::memcpy(previous,selected,12);std::memset(selected,0,12);
    auto tidy=reinterpret_cast<Tidy>(base+0x109b0);
    try {reinterpret_cast<Update>(base+0xe1d0)(manager,results,count,chat);}
    catch(...) {tidy(selected);std::memcpy(selected,previous,12);throw;}
    tidy(previous);
}
void __fastcall completed(unsigned* closure,void*,void** event,long* status) {
    if(*status<0) {reinterpret_cast<Completion>(original_completion)(closure,event,status);return;}
    auto data=static_cast<unsigned*>(*event);
    auto receiver=reinterpret_cast<void*>(closure[13]);
    try {
        update_transaction(reinterpret_cast<unsigned char*>(closure[2])+0x88,
            reinterpret_cast<const void*>(data[6]),data[5],closure[14]!=3);
    }
    // Native numeric lobby attributes use stoi, whose errors are logic_error subclasses.
    catch(const std::invalid_argument&) {if(report_failure(receiver,static_cast<long>(0x8007000du)))return;throw;}
    catch(const std::out_of_range&) {if(report_failure(receiver,static_cast<long>(0x8007000du)))return;throw;}
    // Marked transport rejects an over-budget property bag with length_error.
    catch(const std::length_error&) {if(report_failure(receiver,static_cast<long>(0x8007000du)))return;throw;}
    catch(const std::range_error&) {if(report_failure(receiver,static_cast<long>(0x8007000du)))return;throw;}
    catch(const std::bad_alloc&) {if(report_failure(receiver,static_cast<long>(0x8007000eu)))return;throw;}
    // Receiver exceptions are not update errors; do not replay or undo successful publication.
    status_call(receiver,static_cast<long>(data[1]));
}
}
bool supported(const BuildIdentity& identity) {return multiplayer_search_failure::supported(identity);}
std::vector<HookRequest> hooks_at(std::uintptr_t address) {
    if(!address||(base&&base!=address))throw std::runtime_error("Search recovery module binding differs");
    constexpr unsigned char entry[]{0x55,0x8b,0xec,0x83,0xec,0x08};
    constexpr unsigned char update_call[]{0xe8,0xff,0x5a,0xfd,0xff};
    constexpr unsigned char callback[]{0xff,0x50,0x08};
    if(std::memcmp(reinterpret_cast<void*>(address+0x38680),entry,sizeof entry)||
       std::memcmp(reinterpret_cast<void*>(address+0x386cc),update_call,sizeof update_call)||
       std::memcmp(reinterpret_cast<void*>(address+0x386ea),callback,sizeof callback)||
       *reinterpret_cast<std::uintptr_t*>(address+0x9b2a8)!=address+0x25740||
       *reinterpret_cast<std::uintptr_t*>(address+0x9b3f8)!=address+0x24570||
       *reinterpret_cast<std::uintptr_t*>(address+0x9b564)!=address+0x24200)
        throw std::runtime_error("Search recovery native contract differs");
    auto requests=multiplayer_search_failure::hooks_at(address);
    requests.push_back({"search_result_transaction",0x38680,{entry,entry+sizeof entry},HookKind::inline_hook,
        reinterpret_cast<void*>(completed),&original_completion});
    base=address;
    return requests;
}
}
