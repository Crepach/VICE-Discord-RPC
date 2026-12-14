#pragma once

#include "gameplay.h"

#include <windows.h>
#include <bit>
#include <cwchar>

namespace vodka_rpc {
inline uint64_t process_creation(HANDLE process) noexcept {
    FILETIME creation{}, exit{}, kernel{}, user{};
    if (!GetProcessTimes(process, &creation, &exit, &kernel, &user))
        return 0;
    return (static_cast<uint64_t>(creation.dwHighDateTime) << 32) | creation.dwLowDateTime;
}

template <size_t length>
void mapping_name(wchar_t (&name)[length], DWORD pid, uint64_t created) noexcept {
    swprintf_s(name, L"Local\\VodkaDiscordRPC-%lu-%llu", pid, created);
}

struct alignas(8) SharedGameplay {
    LONG64 sequence;
    LONG64 sampled_at;
    LONG64 flags;
    LONG64 position;
    LONG64 model;
};

inline void write_gameplay(SharedGameplay& shared, const Gameplay* snapshot) noexcept {
    InterlockedIncrement64(&shared.sequence);
    uint64_t flags{};
    uint64_t position{};
    uint64_t model{};
    if (snapshot) {
        flags = static_cast<uint64_t>(snapshot->activity) |
                (static_cast<uint64_t>(snapshot->character) << 8) |
                (static_cast<uint64_t>(snapshot->has_position != 0) << 16) |
                (static_cast<uint64_t>(snapshot->in_mission) << 17);
        position = std::bit_cast<uint32_t>(snapshot->x) |
                   (static_cast<uint64_t>(std::bit_cast<uint32_t>(snapshot->y)) << 32);
        model = snapshot->vehicle_model;
    }
    InterlockedExchange64(&shared.flags, std::bit_cast<LONG64>(flags));
    InterlockedExchange64(&shared.position, std::bit_cast<LONG64>(position));
    InterlockedExchange64(&shared.model, std::bit_cast<LONG64>(model));
    InterlockedExchange64(&shared.sampled_at, snapshot ? static_cast<LONG64>(GetTickCount64()) : 0);
    InterlockedIncrement64(&shared.sequence);
}

inline bool read_gameplay(SharedGameplay& shared, Gameplay& result, ULONGLONG& sampled_at) noexcept {
    const auto sequence = InterlockedCompareExchange64(&shared.sequence, 0, 0);
    if (sequence & 1)
        return false;
    const auto flags = static_cast<uint64_t>(InterlockedCompareExchange64(&shared.flags, 0, 0));
    const auto position = static_cast<uint64_t>(InterlockedCompareExchange64(&shared.position, 0, 0));
    const auto model = static_cast<uint64_t>(InterlockedCompareExchange64(&shared.model, 0, 0));
    const auto timestamp = static_cast<ULONGLONG>(InterlockedCompareExchange64(&shared.sampled_at, 0, 0));
    if (InterlockedCompareExchange64(&shared.sequence, 0, 0) != sequence)
        return false;
    result.activity = static_cast<Activity>(flags & 0xFF);
    result.character = static_cast<Character>((flags >> 8) & 0xFF);
    result.has_position = (flags & (1u << 16)) != 0;
    result.in_mission = (flags & (1u << 17)) != 0;
    result.x = std::bit_cast<float>(static_cast<uint32_t>(position));
    result.y = std::bit_cast<float>(static_cast<uint32_t>(position >> 32));
    result.vehicle_model = model;
    sampled_at = timestamp;
    return true;
}
}
