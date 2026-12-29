#include "module.hpp"
#include "../multiplayer_event_log.hpp"
#include <windows.h>
#include <intrin.h>
#include <array>
#include <cstring>
#include <string>

// The start countdown is the ready value of slot 0 (EE 2024 EXE): 2 at Start, one more per second on the host, 12 starts
// the match. Only 2 and 12 are sent.
// Host: a player who leaves gets an open slot, and SetupWin::check_all_ready passes over open slots, so the match starts
// without that player. The countdown is now called off the way the game does it when somebody takes back Ready.
// A player kicked by the host does not stop the countdown, as before.
// Guest: Ready taken back while the start is on its way leaves this PC in the lobby while the others wait for it. Once
// the host loads the match, this PC follows with the choices everybody was ready with. The match is built from each PC's
// own lists, so later changes are taken back first. The host may answer the late message by setting its ready value back
// to 1 although it already loads. That value is ignored once its loading signal is here.
// Both faults were found and first fixed by Soul (soul-builds) in IRoN / RoN-Fix (MIT, countdown.c).
namespace rf::multiplayer_start_countdown {
namespace {
constexpr std::uint32_t connection_data_rva = 0x80622c;   // MiscAccess::connection_data
constexpr std::uint32_t setup_window_rva = 0x8ab3a0;      // SetupWin::current
constexpr std::uint32_t netsys_rva = 0xa335c8;
constexpr std::uint32_t send_player_rva = 0x54ec40;
constexpr std::uint32_t kick_return_rva = 0x1ba7ee;       // behind delete_player in SetupWin::make_combo_change
constexpr std::uint32_t window_refresh = 0x1f44;          // SetupWin: evaluate the lobby again at the next update
constexpr std::uint32_t window_pending = 0x33ac;          // SetupWin: eight flags for changes that were not applied
constexpr std::uint32_t seat_stride = 0x3b, seat_type = 0x34, seat_ready = 0x3a;
constexpr std::uint8_t start_value = 12;
constexpr int most_attempts = 20;
constexpr ULONGLONG wait_for_host = 60000;               // ms after the start value; nobody waits longer for a player
constexpr ULONGLONG start_grace = 3000;                  // ms in which this PC must have started after following

struct NativeString {
    union { wchar_t buffer[8]; const wchar_t* pointer; };
    std::uint32_t length, capacity;
    std::wstring text() const { return {capacity > 7 ? pointer : buffer, length}; }
};
static_assert(sizeof(NativeString) == 24);
struct Seat {
    std::wstring id;
    std::array<std::uint8_t, 6> choices{};                // type, nation, color, team and two further choices
};

using DeletePlayer = void (__thiscall*)(void*, NativeString);
using SendPlayer = void (__thiscall*)(std::uint8_t*, unsigned, bool);
DeletePlayer original_delete{};
std::uintptr_t image_base;
std::array<Seat, 8> room;
bool room_kept, start_seen, host_loads, following;
int attempts;
ULONGLONG deadline;
multiplayer_event_log::Budget countdown_log{16};

template<class T> T& at(std::uint32_t rva) { return *reinterpret_cast<T*>(image_base + rva); }
std::uint8_t* seat(std::uint8_t* lobby, unsigned slot) { return lobby + seat_stride * slot; }
const NativeString& seat_id(const std::uint8_t* player) { return *reinterpret_cast<const NativeString*>(player); }
bool is_host() {
    auto* netsys = at<void**>(netsys_rva);
    return netsys && reinterpret_cast<bool (__thiscall*)(void*)>((*reinterpret_cast<void***>(netsys))[4])(netsys);
}
void send(std::uint8_t* lobby, unsigned slot) { reinterpret_cast<SendPlayer>(image_base + send_player_rva)(lobby, slot, false); }
void refresh(std::uintptr_t window) { *reinterpret_cast<int*>(window + window_refresh) = 1; }

int players(std::uint8_t* lobby) {
    int count = 0;
    for (unsigned i = 0; i < 8; ++i) count += seat(lobby, i)[seat_type] == 0 && seat_id(seat(lobby, i)).length != 0;
    return count;
}

// The callers leave ECX undefined because the original uses the global object. The original destroys the string,
// which is passed by value.
void __fastcall delete_player(void* self, void*, NativeString id) {
    auto* lobby = at<std::uint8_t*>(connection_data_rva);
    if (!lobby) return original_delete(self, id);
    const bool kicked = reinterpret_cast<std::uintptr_t>(_ReturnAddress()) == image_base + kick_return_rva;
    const int before = players(lobby);
    original_delete(self, id);
    const auto ready = lobby[seat_ready];
    if (kicked || ready < 2 || ready >= start_value || players(lobby) >= before || !is_host()) return;
    lobby[seat_ready] = 1;                                // same steps as the original in SetupWin::update_interface
    send(lobby, 0);
    if (const auto window = at<std::uintptr_t>(setup_window_rva)) refresh(window);
    multiplayer_event_log::write(countdown_log, "multiplayer_start_countdown", "a player left at step %d: start called off", ready - 2);
}

void forget_start() {
    room_kept = start_seen = host_loads = following = false;
    attempts = 0;
}

void before_ready_check(safetyhook::Context& context) {
    // EDI: ready value of slot 0. Without a countdown nothing of the last one may count.
    const auto ready = context.edi & 0xff;
    if (ready >= start_value) {
        if (!start_seen) deadline = GetTickCount64() + wait_for_host;
        start_seen = true;
    } else if (ready >= 2) {
        const bool kept = room_kept;
        forget_start();
        room_kept = kept;
    } else if (!start_seen || !room_kept || GetTickCount64() >= deadline || is_host()) {
        forget_start();
    } else if (host_loads) {
        auto* lobby = at<std::uint8_t*>(connection_data_rva);
        if (!lobby) return;
        lobby[seat_ready] = start_value;                  // only on this PC; the original goes on as if it had stayed
        context.edi = (context.edi & ~0xffu) | start_value;
    }
}

void keep_room(std::uint8_t* lobby) {
    for (unsigned i = 0; i < 8; ++i) {
        const auto* player = seat(lobby, i);
        room[i].id = seat_id(player).text();
        std::memcpy(room[i].choices.data(), player + seat_type, room[i].choices.size());
    }
    room_kept = true;
}

void follow(std::uint8_t* lobby, std::uintptr_t window) {
    for (unsigned i = 0; i < 8; ++i)                      // never start into a different room
        if (seat(lobby, i)[seat_type] != room[i].choices[0] || seat_id(seat(lobby, i)).text() != room[i].id) return;
    const auto* own = *reinterpret_cast<const std::uint8_t* const*>(at<std::uintptr_t>(netsys_rva) + 0x28);
    const auto own_id = own ? reinterpret_cast<const NativeString*>(own + 0x2c)->text() : std::wstring{};
    const auto is_own = [&](unsigned i) { return !own_id.empty() && room[i].id == own_id; };
    ++attempts;
    bool changed = false;
    for (unsigned i = 0; i < 8; ++i) {
        auto* choices = seat(lobby, i) + seat_type;
        auto& pending = *reinterpret_cast<std::uint8_t*>(window + window_pending + i);
        changed |= pending != 0;
        pending = 0;
        if (std::memcmp(choices, room[i].choices.data(), room[i].choices.size()) == 0) continue;
        std::memcpy(choices, room[i].choices.data(), room[i].choices.size());
        changed = true;
        if (is_own(i)) send(lobby, i);
    }
    refresh(window);
    if (changed) return;                                  // the window's lists take the choices over first
    for (unsigned i = 1; i < 8; ++i) {
        auto* player = seat(lobby, i);
        if (player[seat_type] != 0 || player[seat_ready] != 0 || room[i].id.empty()) continue;
        player[seat_ready] = 1;
        if (is_own(i)) send(lobby, i);
    }
    multiplayer_event_log::write(countdown_log, "multiplayer_start_countdown", "the host already loads: following the start");
}

void after_ready_check(safetyhook::Context& context) {
    // EAX: everybody is ready. EDI: ready value of slot 0. ESI: setup window.
    auto* lobby = at<std::uint8_t*>(connection_data_rva);
    const auto ready = context.edi & 0xff;
    if (!lobby || is_host()) return;
    if (context.eax) {
        if (ready < start_value) keep_room(lobby);
        else if (!attempts) forget_start();               // the match starts normally
        else if (!following) {
            following = true;                             // the host's older value 1 may still arrive before the start
            deadline = GetTickCount64() + start_grace;
        }
    } else if (ready == start_value && room_kept && host_loads && !following && attempts < most_attempts) {
        follow(lobby, context.esi);
    }
}

void sync_signal(safetyhook::Context& context) {
    // EAX: sending NetPlayer, flags at +0x20 (1 host, 4 this PC). The host's first signal shows that it loads the match.
    const auto* lobby = at<const std::uint8_t*>(connection_data_rva);
    const auto window = at<std::uintptr_t>(setup_window_rva);
    if (!room_kept || host_loads || !lobby || !window || !context.eax || (!start_seen && lobby[seat_ready] != start_value)) return;
    if ((*reinterpret_cast<const std::uint32_t*>(context.eax + 0x20) & 5) != 1) return;
    host_loads = true;
    refresh(window);
}
}

ModuleCheck check(const BuildIdentity& identity) {
    return is_ee2024(identity) ? ModuleCheck{Status::ok, "Stop the start countdown when a player leaves"}
                              : ModuleCheck{Status::unsupported_build, "Unsupported game build"};
}

std::vector<HookRequest> hooks(const BuildIdentity&) {
    return hooks_at(reinterpret_cast<std::uintptr_t>(GetModuleHandleW(nullptr)));
}

std::vector<HookRequest> hooks_at(std::uintptr_t base) {
    image_base = base;
    forget_start();
    countdown_log.reset();
    return {
        {"countdown_player_left", 0x54fde0, {0x55, 0x8b, 0xec, 0x6a, 0xff}, HookKind::inline_hook,
         reinterpret_cast<void*>(delete_player), reinterpret_cast<void**>(&original_delete)},
        // SetupWin::update_interface: cmp edi,1 ; jbe
        {"countdown_state", 0x1b6feb, {0x83, 0xff, 0x01, 0x0f, 0x86, 0x48, 0x01, 0x00, 0x00}, HookKind::mid_hook,
         reinterpret_cast<void*>(before_ready_check)},
        // after check_all_ready: test eax,eax ; je
        {"countdown_ready_result", 0x1b6ffb, {0x85, 0xc0, 0x0f, 0x84, 0x0f, 0x01, 0x00, 0x00}, HookKind::mid_hook,
         reinterpret_cast<void*>(after_ready_check)},
        // NetDaemon::process, case 0x0a: mov ecx,eax ; call SyncPoint::process_sync_signal
        {"countdown_host_loads", 0x5511c5, {0x8b, 0xc8, 0xe8, 0x84, 0x8f, 0xfe, 0xff}, HookKind::mid_hook,
         reinterpret_cast<void*>(sync_signal)},
    };
}
}
