#pragma once
#include "core/module.hpp"
namespace rf::multiplayer_text_codec {
bool receiver_supported(const BuildIdentity&);
using ReceiverDecoder=void*(*)(void*,const char**,const char**,unsigned,unsigned,std::uintptr_t,std::uintptr_t);
std::vector<HookRequest> receiver_hooks_at(std::uintptr_t,bool consume_cache=false,ReceiverDecoder decode=nullptr);
}
