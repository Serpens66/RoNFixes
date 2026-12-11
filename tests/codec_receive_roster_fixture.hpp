#pragma once

#include <array>

namespace rise_roster_fixture {
#include "roster-publication-fixture.hpp"
}

namespace rf::multiplayer_member_batch {
std::vector<HookRequest> hooks_at(std::uintptr_t base);
}

namespace {
struct TestEntity {
    const char* id;
    const char* type;
};

struct TestMemberUpdate {
    TestEntity member;
    unsigned propertyCount;
    const char* const* propertyKeys;
    bool connectionStatusUpdated;
};
static_assert(sizeof(TestMemberUpdate) == 0x14);

struct TestMember {
    std::string id;
    std::string name;
    std::string account;
    std::string version;
    std::string readyKey;
};
using TestFields = std::unordered_map<std::wstring, std::wstring>;
std::array<TestMember, 4> testMembers;

const TestMember& fixtureMember(const TestEntity* entity) {
    for (const auto& member : testMembers) {
        if (member.id == entity->id) return member;
    }
    throw std::logic_error("unexpected member");
}

int __stdcall fixtureMemberKeys(void*, const TestEntity* entity, unsigned* count, const char*** keys) {
    static const char* key;
    key = fixtureMember(entity).readyKey.c_str();
    *count = 1;
    *keys = &key;
    return 0;
}

int __stdcall fixtureMemberProperty(void*, const TestEntity* entity, const char* key, const char** value) {
    const auto& member = fixtureMember(entity);
    const std::string_view property(key);
    if (property == "name") *value = member.name.c_str();
    else if (property == "platform") *value = "Steam";
    else if (property == "platformId") *value = member.account.c_str();
    else if (property == "versionId") *value = member.version.c_str();
    else if (property == member.readyKey) *value = "1";
    else throw std::logic_error("unexpected member property");
    return 0;
}

TestFields fixtureRoster(const byte* dto) {
    const auto first = word(dto, 0x5c);
    const auto last = word(dto, 0x60);
    check(last >= first && last - first <= 4 * 0x60 && (last - first) % 0x60 == 0, "member vector bounds");
    TestFields result;
    for (auto item = first; item != last; item += 0x60) {
        const auto* member = reinterpret_cast<const byte*>(item);
        check(result.emplace(wide(member), wide(member + 0x18)).second, "duplicate member DTO");
    }
    return result;
}

struct PublishedLobby {
    TestFields players;
    TestFields settings;
    unsigned calls{};
};

void __cdecl fixtureLogFormat(void*, const wchar_t*, ...) {}
void __fastcall fixtureLogLine(void*, void*, void*) {}
void __fastcall fixtureStringClose(void*, void*) {}
int __fastcall fixtureSameOwner(void*, void*, void*) { return 0; }
void __fastcall fixtureRefreshManager(void*, void*, const byte*) {}
void* __fastcall fixtureAssignDto(void* dest, void*, const byte*) { return dest; }
void __fastcall fixtureGameSpyUpdate(void* manager, const byte* dto) {
    auto& published = **reinterpret_cast<PublishedLobby**>(static_cast<byte*>(manager) + 0x68);
    ++published.calls;
    published.players = fixtureRoster(dto);
    published.settings = attributes(dto);
}

class FixturePublication {
    byte* image_;
    alignas(void*) byte net_[0x400]{};
    alignas(void*) byte manager_[0x80]{};
    alignas(void*) byte online_[0x30]{};
    void* netTable_[48]{};
    void* managerTable_[14]{};
    void* capture_ = net_;
    void* data_ = online_;
    void* instance_ = &data_;

    template<class T>
    static T& field(byte* object, unsigned offset) {
        return *reinterpret_cast<T*>(object + offset);
    }

    void branch(unsigned rva, const void* target) {
        image_[rva] = 0xe9;
        const auto displacement = reinterpret_cast<unsigned>(target) - reinterpret_cast<unsigned>(image_ + rva + 5);
        std::memcpy(image_ + rva + 1, &displacement, sizeof displacement);
    }

public:
    PublishedLobby published;

    FixturePublication() : image_(static_cast<byte*>(VirtualAlloc(nullptr, 0xb00000, MEM_RESERVE | MEM_COMMIT, PAGE_EXECUTE_READWRITE))) {
        check(image_, "allocate isolated publication fixture");
        for (const auto& segment : rise_roster_fixture::segments) {
            std::memcpy(image_ + segment.rva, segment.bytes.data(), segment.bytes.size());
        }
        for (auto rva : rise_roster_fixture::relocs) field<unsigned>(image_, rva) += reinterpret_cast<unsigned>(image_) - 0x400000;
        branch(0x61cf40, reinterpret_cast<void*>(fixtureStringClose));
        branch(0x2cd30, reinterpret_cast<void*>(fixtureSameOwner));
        branch(0x4b5b0, reinterpret_cast<void*>(fixtureAssignDto));
        branch(0x562c70, reinterpret_cast<void*>(fixtureGameSpyUpdate));
        netTable_[0xb4 / 4] = reinterpret_cast<void*>(fixtureLogLine);
        netTable_[0xbc / 4] = reinterpret_cast<void*>(fixtureLogFormat);
        managerTable_[0x34 / 4] = reinterpret_cast<void*>(fixtureRefreshManager);
        field<void**>(net_, 0) = netTable_;
        field<void**>(manager_, 0) = managerTable_;
        field<PublishedLobby*>(manager_, 0x68) = &published;
        field<void*>(online_, 0x28) = manager_;
        field<void*>(image_, 0xa335c8) = net_;
        field<void*>(image_, 0x8c4b40) = &instance_;
        FlushInstructionCache(GetCurrentProcess(), image_, 0xb00000);
    }

    ~FixturePublication() { VirtualFree(image_, 0, MEM_RELEASE); }

    void pending(bool value) { field<unsigned>(manager_, 0x64) = value; }

    void remote(const byte* update, bool changed) {
        reinterpret_cast<void(__thiscall*)(void*, const byte*, bool)>(image_ + 0x4b080)(&capture_, update, changed);
    }

    void complete(const byte* latest) {
        pending(false);
        reinterpret_cast<void(__thiscall*)(void*, const byte*)>(image_ + 0x4abd0)(&capture_, latest);
    }
};

struct RosterCapture {
    void** table;
    FixturePublication& publication;
    TestFields players;
    TestFields settings;
    std::wstring sender;
    unsigned calls{};
};

// The notification owns the DTO only until this callback returns.
void __fastcall captureRoster(RosterCapture* capture, void*, const byte* update, const bool* changed) {
    check(*changed, "expected game-lobby update");
    ++capture->calls;
    capture->sender = wide(update + 4);
    capture->players = fixtureRoster(update + 0x64);
    capture->settings = attributes(update + 0x64);
    capture->publication.remote(update, *changed);
}

class FixtureGameLobby {
    alignas(8) byte proxy_[0x500]{};
public:
    FixtureGameLobby(Input& input, RosterCapture& capture) {
        reinterpret_cast<void*(__thiscall*)(void*)>(base + 0x139d0)(proxy_);
        assign(proxy_ + 0xa0 + 0x11c, input.id, static_cast<unsigned>(strlen(input.id)));
        *reinterpret_cast<RosterCapture**>(proxy_ + 0x2c) = &capture;
        *reinterpret_cast<Input**>(proxy_ + 0x46c) = &input;
        *reinterpret_cast<const char**>(proxy_ + 0x478) = testMembers.front().id.c_str();
    }

    ~FixtureGameLobby() {
        *reinterpret_cast<RosterCapture**>(proxy_ + 0x2c) = nullptr;
        *reinterpret_cast<Input**>(proxy_ + 0x46c) = nullptr;
        reinterpret_cast<void(__thiscall*)(void*)>(base + 0x13c30)(proxy_);
    }

    void update(Input& input, std::span<const TestMemberUpdate> updates, bool settingsChanged) {
        alignas(8) byte event[0x24]{};
        *reinterpret_cast<unsigned*>(event) = 7; // PFLobbyUpdatedStateChange
        *reinterpret_cast<Input**>(event + 4) = &input;
        if (settingsChanged) {
            *reinterpret_cast<unsigned*>(event + 0x14) = static_cast<unsigned>(input.keys.size());
            *reinterpret_cast<const char* const**>(event + 0x18) = input.keys.data();
        }
        *reinterpret_cast<unsigned*>(event + 0x1c) = static_cast<unsigned>(updates.size());
        *reinterpret_cast<const TestMemberUpdate**>(event + 0x20) = updates.data();
        reinterpret_cast<void(__thiscall*)(void*, const void*, long)>(base + 0x36c30)(proxy_, event, 0);
    }

    const byte* dto() {
        return reinterpret_cast<const byte*(__thiscall*)(void*)>(base + 0x4050)(proxy_ + 0xa0);
    }
};

void fixtureSpeed(Input& input, const char* speed) {
    const codec::OwnedFields settings{{"gamespeed", speed}};
    input.fields = codec::encode_transport(codec::field_views(settings), codec::PacketSpace::private_data, {});
    input.keys.clear();
    for (const auto& field : input.fields) input.keys.push_back(field.first.c_str());
}

void combinedMemberSettings(bool batchFixed, bool pending) {
    Import properties(0x981f0, reinterpret_cast<void*>(fixtureMemberProperty));
    Import keys(0x981f4, reinterpret_cast<void*>(fixtureMemberKeys));
    void* table[]{nullptr, nullptr, reinterpret_cast<void*>(captureRoster)};
    for (unsigned count : {3u, 4u}) {
        for (unsigned ownPosition = 0; ownPosition < count; ++ownPosition) {
            std::cout << "combined players=" << count << " local-position=" << ownPosition
                      << " batch-fix=" << batchFixed << " pending=" << pending << '\n';
            for (unsigned player = 0; player < count; ++player) {
                const auto suffix = std::to_string(player);
                testMembers[player] = {"id" + suffix, "Old" + suffix, "7656119800000000" + suffix,
                                       std::to_string(10 + player), "_steam_ready_" + suffix};
            }
            Input input{"game"};
            FixturePublication publication;
            RosterCapture capture{table, publication};
            FixtureGameLobby game(input, capture);
            std::array<TestMemberUpdate, 4> updates{};
            std::array<std::array<const char*, 3>, 4> changedKeys{};
            fixtureSpeed(input, "2");
            for (unsigned player = 0; player < count; ++player) {
                const auto position = (ownPosition + player) % count;
                changedKeys[position] = {"name", "versionId", testMembers[player].readyKey.c_str()};
                updates[position] = {{testMembers[player].id.c_str(), "title_player_account"},
                                     static_cast<unsigned>(changedKeys[position].size()), changedKeys[position].data(), false};
                game.update(input, std::span(&updates[position], 1), player == 0);
            }
            check(capture.players.size() == count && capture.settings.at(L"gamespeed") == L"2",
                  "initial roster and Normal speed");
            check(publication.published.players == capture.players && publication.published.settings == capture.settings,
                  "initial roster and settings reach the display handoff");
            publication.published.calls = 0;
            publication.pending(pending);
            for (unsigned player = 0; player < count; ++player) testMembers[player].name = "New" + std::to_string(player);
            fixtureSpeed(input, "3");
            capture.calls = 0;
            game.update(input, std::span(updates).first(count), true);
            check(capture.calls == 1 && capture.players == fixtureRoster(game.dto()),
                  "one publication with the whole cached roster");
            check(capture.players.size() == count && capture.settings.at(L"gamespeed") == L"3",
                  "retained roster and Fast speed");
            check(publication.published.calls == (pending ? 0u : 1u), "local pending changes gate display publication");
            check(publication.published.settings.at(L"gamespeed") == (pending ? L"2" : L"3"),
                  "display handoff uses the expected settings during local changes");
            for (unsigned position = 0; position < count; ++position) {
                const unsigned player = (position + count - ownPosition) % count;
                const auto suffix = std::to_wstring(player);
                const auto expected = (batchFixed || position == 0 ? L"New" : L"Old") + suffix;
                check(capture.players.at(L"id" + suffix) == expected, "member name revision in published DTO");
            }
            const auto firstPlayer = (count - ownPosition) % count;
            check(capture.sender == L"id" + std::to_wstring(firstPlayer), "native notification names the first member");
            for (unsigned player = 0; player < count; ++player) {
                const auto key = L"steam_ready_" + std::to_wstring(player);
                check(capture.settings.at(key) == L"0", "speed change resets each Ready attribute");
            }
            // A batch that leaves out one player must preserve that player's record.
            auto prior = capture.players;
            for (unsigned position = 0; position < count - 1; ++position) {
                const auto player = (position + count - ownPosition) % count;
                testMembers[player].name = "Last" + std::to_string(player);
                if (batchFixed || position == 0) {
                    prior[L"id" + std::to_wstring(player)] = L"Last" + std::to_wstring(player);
                }
            }
            game.update(input, std::span(updates).first(count - 1), false);
            check(capture.players == prior && capture.settings.at(L"gamespeed") == L"3",
                  "partial update preserves unchanged members and settings");
            for (unsigned position = 0; position < count; ++position) {
                const auto player = (position + count - ownPosition) % count;
                const auto key = L"steam_ready_" + std::to_wstring(player);
                const bool changed = position < count - 1 && (batchFixed || position == 0);
                check(capture.settings.at(key) == (changed ? L"1" : L"0"), "Ready updates only for changed members");
            }
            if (pending) {
                check(publication.published.calls == 0, "display still waits for local send completion");
                publication.complete(game.dto());
            }
            check(publication.published.calls == (pending ? 1u : 2u), "display publication count");
            check(publication.published.players == capture.players && publication.published.settings == capture.settings,
                  "latest roster, speed and Ready values reach the display handoff");
        }
    }
}
}
