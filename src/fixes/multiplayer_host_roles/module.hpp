#pragma once
#include "core/module.hpp"
namespace rf::multiplayer_host_roles {
bool supported_net(const BuildIdentity&);
bool supported_rise(const BuildIdentity&);
std::vector<HookRequest> net_hooks_at(std::uintptr_t base);
std::vector<HookRequest> rise_hooks_at(std::uintptr_t rise_base,std::uintptr_t net_base);
std::vector<HookRequest> staging_join_hooks_at(std::uintptr_t rise_base);
}
