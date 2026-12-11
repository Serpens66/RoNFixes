#pragma once
#include <cstdint>
namespace rf::save_load {
enum class Phase { reading, deferred, committing, committed, inactive };
struct Attempt {
    Attempt* previous;
    void* setup;
    std::uintptr_t frame;
    void* package;
    Phase phase;
};
extern thread_local Attempt* current;
using OpenSave = int (__thiscall*)(void*);
int invoke_with_attempt(void* setup, OpenSave original, bool enabled);
}
